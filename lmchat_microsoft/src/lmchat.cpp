/*
    lmchat.cpp - LM Studio chat client for DOS/8088 using mTCP
    Copyright (C) 2026 Felipe Spencer Picada

    Based on mTCP HTGet by Michael B. Brutman (mbbrutman@gmail.com)
    mTCP web page: http://www.brutman.com/mTCP

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    Description:
      lmchat connects to a LM Studio (or compatible OpenAI-API) server
      and sends chat/completion requests.  Responses are printed as plain
      text to stdout.

      Single-shot mode  : lmchat <host> <port> <model> <prompt>
      Interactive mode  : lmchat <host> <port> <model> -i
      Interactive mode  : lmchat <host> <port> <model> <prompt> -i

    Build requirements:
      Open Watcom 2.0 (wpp / wlink) targeting DOS real mode, wmake
      mTCP source (TCPLIB + TCPINC + INCLUDE) - same layout as Brutman's zip
      jsmn.h (bundled)

    Memory model: Large (-ml) so code+data can each exceed 64 KB.
    Target CPU  : 8088 (-0) - no 286+ instructions generated.
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/* mTCP - include order matches APPS/HTGET/HTGET.CPP */
#include "types.h"
#include "timer.h"
#include "trace.h"
#include "utils.h"
#include "packet.h"
#include "arp.h"
#include "tcp.h"
#include "tcpsockm.h"
#include "udp.h"
#include "dns.h"

/* jsmn JSON parser */
#include "jsmn.h"

/* -------------------------------------------------------------------------
   Constants
   ---------------------------------------------------------------------- */

#define LMCHAT_VERSION        "1.35"
#define API_PATH                "/v1/chat/completions"
#define MAX_FILTERED_ARGS       6
#define LMCHAT_CONNECT_TIMEOUT 15000ul   /* ms to wait for TCP connect  */
#define LMCHAT_RECV_TIMEOUT    60000ul   /* ms to wait for first data   */
#define LMCHAT_IDLE_TIMEOUT    10000ul   /* ms of silence before giving up */

/* recvBuf is malloc'd to far heap after initStack (keeps DGROUP near-heap healthy). */
#define RECV_BUF_SIZE  16384
#define SEND_BUF_SIZE  4096
#define JSON_BUF_SIZE  8192
#define MAX_TOKENS     256
#define MAX_MSG_LEN    512  /* user input line cap (DOS RAM)              */
/* One assistant reply extracted from JSON (code blocks exceed MAX_MSG_LEN). */
#define MAX_REPLY_EXTRACT 8192

/* -------------------------------------------------------------------------
   Global state
   ---------------------------------------------------------------------- */

static char serverHost[128];
static int  serverPort;
static char modelName[128];

/* Receive accumulation buffer - allocated on far heap after initStack */
static char *recvBuf = NULL;
static int   recvLen = 0;

/* Flag set by Ctrl-Break / Ctrl-C handler */
static volatile int stopFlag = 0;

/* -o logfile: opened after mTCP init, truncated once per run; assistant replies appended */
static FILE *sessionLog = NULL;

/* -------------------------------------------------------------------------
   Ctrl-Break / Ctrl-C handler (passed twice to Utils::initStack; see HTGET)
   ---------------------------------------------------------------------- */
void __interrupt __far ctrlBreakHandler( void ) {
    stopFlag = 1;
}

/* -------------------------------------------------------------------------
   MS-DOS: keep lines short (<=78 chars) for 80-column text mode; ASCII only.
   ---------------------------------------------------------------------- */
static void printBanner( void ) {
    fprintf( stderr,
             "lmchat v%s  --  LM Studio client for DOS\n"
             "Created by Felipe Spencer Picada (c) 2026\n"
             "Based on mTCP HTGet by Michael B. Brutman\n"
             "Includes code from jsmn; see LICENSE.\n"
             "Built with Open Watcom 1.9\n"
             "API: %s\n",
             LMCHAT_VERSION, API_PATH );
}

/* -------------------------------------------------------------------------
   Parse argv: optional -o logfile, then host port model [prompt|-i].
   Returns count of remaining args, or -1 on syntax error.
   ---------------------------------------------------------------------- */
static int filter_args( int argc, char **argv, char **filtered, char **logpath ) {
    int i;
    int n = 0;

    *logpath = NULL;
    for ( i = 1; i < argc; i++ ) {
        if ( strcmp( argv[i], "-o" ) == 0 ) {
            if ( *logpath != NULL ) return -1;
            if ( i + 1 >= argc ) return -1;
            *logpath = argv[++i];
        } else {
            if ( n >= MAX_FILTERED_ARGS ) return -1;
            filtered[n++] = argv[i];
        }
    }
    return n;
}

/* Append one assistant reply (already unescaped); real newlines, trailing LF */
static void logAssistantReply( const char *reply ) {
    if ( sessionLog == NULL || reply == NULL ) return;
    fputs( reply, sessionLog );
    fputc( '\n', sessionLog );
    fflush( sessionLog );
}

/* -------------------------------------------------------------------------
   Utility: escape a C string into JSON form (no Unicode escaping needed
   for basic ASCII text on DOS).  dst must be large enough.
   ---------------------------------------------------------------------- */
static void jsonEscape( const char *src, char *dst, int dstSize ) {
    int d = 0;
    while ( *src ) {
        char c = *src++;
        if ( c == '\\' || c == '"' ) {
            if ( d >= dstSize - 3 ) break;  /* need 2 chars + null */
            dst[d++] = '\\';
            dst[d++] = c;
        } else if ( c == '\n' ) {
            if ( d >= dstSize - 3 ) break;  /* need 2 chars + null */
            dst[d++] = '\\';
            dst[d++] = 'n';
        } else if ( c == '\r' ) {
            continue;
        } else {
            if ( d >= dstSize - 2 ) break;  /* need 1 char + null */
            dst[d++] = c;
        }
    }
    dst[d] = '\0';
}

/* -------------------------------------------------------------------------
   Build the JSON body for /v1/chat/completions.
   Returns number of bytes written into buf, or -1 on overflow.
   snprintf return value is checked before accumulating to prevent the
   negative-size wrap-around that occurs when n >= bufSize.
   ---------------------------------------------------------------------- */
static int buildRequestBody( char *buf, int bufSize,
                              const char *userPrompt ) {
    static char escaped[MAX_MSG_LEN * 2];
    int n, written;

    n = 0;

    written = snprintf( buf + n, bufSize - n,
                        "{\"model\":\"%s\",\"stream\":false,\"messages\":[",
                        modelName );
    if ( written < 0 || written >= bufSize - n ) return -1;
    n += written;

    jsonEscape( userPrompt, escaped, sizeof(escaped) );
    written = snprintf( buf + n, bufSize - n,
                        "{\"role\":\"user\",\"content\":\"%s\"}",
                        escaped );
    if ( written < 0 || written >= bufSize - n ) return -1;
    n += written;

    written = snprintf( buf + n, bufSize - n, "]}" );
    if ( written < 0 || written >= bufSize - n ) return -1;
    n += written;

    return n;
}

/* -------------------------------------------------------------------------
   Build the full HTTP POST request.
   Returns bytes written or -1 on overflow.
   ---------------------------------------------------------------------- */
static int buildHttpRequest( char *buf, int bufSize,
                              const char *body, int bodyLen ) {
    int n = 0;
    n += snprintf( buf + n, bufSize - n,
                   "POST %s HTTP/1.0\r\n"
                   "Host: %s:%d\r\n"
                   "Content-Type: application/json\r\n"
                   "Content-Length: %d\r\n"
                   "Connection: close\r\n"
                   "\r\n",
                   API_PATH, serverHost, serverPort, bodyLen );
    if ( n + bodyLen >= bufSize ) return -1;
    memcpy( buf + n, body, bodyLen );
    n += bodyLen;
    buf[n] = '\0';
    return n;
}

/* -------------------------------------------------------------------------
   Parse the HTTP response already accumulated in recvBuf[0..recvLen-1].
   Find the JSON body, extract choices[0].message.content, print it.
   Sets *assistantReply to the extracted content (static buf) for logging.
   Returns 1 on success, 0 on parse failure.
   ---------------------------------------------------------------------- */
static int parseAndPrint( char **assistantReply ) {
    /* Find end of HTTP headers */
    char *bodyStart = NULL;
    char *p;

    *assistantReply = NULL;

    if ( recvLen < 0 || recvLen > RECV_BUF_SIZE ) {
        fprintf( stderr,
                 "\r\nError: Received length is out of range; cannot parse.\n" );
        return 0;
    }
    recvBuf[recvLen] = '\0';

    /* Look for \r\n\r\n or \n\n */
    p = strstr( recvBuf, "\r\n\r\n" );
    if ( p ) bodyStart = p + 4;
    else {
        p = strstr( recvBuf, "\n\n" );
        if ( p ) bodyStart = p + 2;
    }

    if ( !bodyStart ) {
        fprintf( stderr, "\r\nError: Could not find HTTP response body.\n" );
        return 0;
    }

    /* Check HTTP status line */
    if ( strncmp( recvBuf, "HTTP/", 5 ) == 0 ) {
        int code = 0;
        char *sp = strchr( recvBuf, ' ' );
        if ( sp ) code = atoi( sp + 1 );
        if ( code != 200 ) {
            fprintf( stderr, "\r\nServer returned HTTP %d\n", code );
            /* Still try to print body for error info */
            fprintf( stderr, "%s\n", bodyStart );
            return 0;
        }
    }

    /* Parse JSON */
    {
        jsmn_parser  parser;
        jsmntok_t    tok[MAX_TOKENS];
        int          r;
        int          bodyLen = recvLen - (int)(bodyStart - recvBuf);
        /* Temporary extraction buffers */
        static char  content[MAX_REPLY_EXTRACT];
        int          i;

        jsmn_init( &parser );
        r = jsmn_parse( &parser, bodyStart, bodyLen, tok, MAX_TOKENS );

        if ( r < 0 ) {
            fprintf( stderr, "\r\nError parsing JSON (code %d).\n", r );
            /* Fallback: print raw body */
            printf( "%s\n", bodyStart );
            return 0;
        }

        /*
         * Walk tokens looking for the sequence:
         *  "choices" -> array -> object -> "message" -> object -> "content"
         * We do a simple linear scan for key "content" after "message".
         * This is robust enough for the OpenAI /v1/chat/completions shape.
         */
        content[0] = '\0';
        for ( i = 1; i < r - 1; i++ ) {
            if ( tok[i].type == JSMN_STRING ) {
                int kLen = tok[i].end - tok[i].start;
                if ( kLen == 7 &&
                     strncmp( bodyStart + tok[i].start, "content", 7 ) == 0 ) {
                    /* Next token is the value */
                    int vLen = tok[i+1].end - tok[i+1].start;
                    if ( vLen >= MAX_REPLY_EXTRACT )
                        vLen = MAX_REPLY_EXTRACT - 1;
                    strncpy( content, bodyStart + tok[i+1].start, vLen );
                    content[vLen] = '\0';
                    break;
                }
            }
        }

        if ( content[0] == '\0' ) {
            /* Try "error" key for error messages */
            for ( i = 1; i < r - 1; i++ ) {
                if ( tok[i].type == JSMN_STRING ) {
                    int kLen = tok[i].end - tok[i].start;
                    if ( kLen == 7 &&
                         strncmp( bodyStart + tok[i].start, "message", 7 ) == 0 ) {
                        int vLen = tok[i+1].end - tok[i+1].start;
                        if ( vLen >= MAX_REPLY_EXTRACT )
                            vLen = MAX_REPLY_EXTRACT - 1;
                        strncpy( content, bodyStart + tok[i+1].start, vLen );
                        content[vLen] = '\0';
                        break;
                    }
                }
            }
            if ( content[0] != '\0' ) {
                fprintf( stderr, "Server error: %s\n", content );
                return 0;
            }
            fprintf( stderr, "\r\nCould not extract content from response.\n" );
            return 0;
        }

        /* Unescape common JSON escape sequences in-place */
        {
            char *src = content;
            char *dst = content;
            while ( *src ) {
                if ( *src == '\\' && *(src+1) ) {
                    src++;
                    switch ( *src ) {
                    case 'n': *dst++ = '\n'; break;
                    case 'r': /* skip CR */  break;
                    case 't': *dst++ = '\t'; break;
                    case '"': *dst++ = '"';  break;
                    case '\\': *dst++ = '\\'; break;
                    default:   *dst++ = *src; break;
                    }
                    src++;
                } else {
                    *dst++ = *src++;
                }
            }
            *dst = '\0';
        }

        printf( "%s\n", content );

        *assistantReply = content;
        return 1;
    }
}

/* After TcpSocket::close(), re-queue the object (mtcp TELNET.CPP pattern).
   close() -> destroy() does not call freeSocket; pool stays empty without this. */
static void lmchatReleaseSocket( TcpSocket **sockPtr ) {
    TcpSocket *s = *sockPtr;

    if ( s == NULL ) return;
    s->close( );
    TcpSocketMgr::freeSocket( s );
    *sockPtr = NULL;
}

/* -------------------------------------------------------------------------
   Send one request and receive full response.
   prompt      : user text
   Returns 1 on success, 0 on error.
   ---------------------------------------------------------------------- */
static int doRequest( const char *prompt ) {
    static char jsonBody  [JSON_BUF_SIZE];
    static char httpReq   [JSON_BUF_SIZE + 512];
    int         bodyLen, reqLen;
    IpAddr_t    serverAddr;
    TcpSocket  *sock = NULL;
    int         rc   = 0;
    char       *assistantReply;
    clockTicks_t recvWaitStart = 0;
    clockTicks_t lastDataTick  = 0;

    /* ----- Build request ------------------------------------------------ */
    bodyLen = buildRequestBody( jsonBody, sizeof(jsonBody), prompt );
    if ( bodyLen < 0 ) {
        fprintf( stderr, "Error: prompt too long.\n" );
        return 0;
    }

    reqLen = buildHttpRequest( httpReq, sizeof(httpReq), jsonBody, bodyLen );
    if ( reqLen < 0 ) {
        fprintf( stderr, "Error: request too large.\n" );
        return 0;
    }

    /* ----- Resolve hostname (same pattern as HTGET resolve) ------------ */
    {
        int8_t dnsRc = Dns::resolve( serverHost, serverAddr, 1 );
        if ( dnsRc < 0 ) {
            fprintf( stderr, "DNS lookup failed for %s\n", serverHost );
            return 0;
        }

        while ( Dns::isQueryPending( ) ) {
            if ( stopFlag ) { fprintf( stderr, "Aborted.\n" ); return 0; }
            PACKET_PROCESS_MULT( 5 );
            Arp::driveArp( );
            Tcp::drivePackets( );
            Dns::drivePendingQuery( );
        }

        dnsRc = Dns::resolve( serverHost, serverAddr, 0 );
        if ( dnsRc != 0 ) {
            fprintf( stderr, "DNS lookup failed for %s\n", serverHost );
            return 0;
        }
    }

    /* ----- Open TCP connection (non-blocking connect + poll, like HTGET) */
    sock = TcpSocketMgr::getSocket( );
    if ( sock == NULL ) {
        fprintf( stderr, "No TCP sockets available.\n" );
        return 0;
    }

    if ( sock->setRecvBuffer( RECV_BUF_SIZE ) ) {
        fprintf( stderr, "Error creating socket.\n" );
        lmchatReleaseSocket( &sock );
        return 0;
    }

    {
        uint16_t   localPort = (uint16_t)( 2048 + ( rand( ) & 0x3FFF ) );
        clockTicks_t connStart = TIMER_GET_CURRENT( );

        if ( sock->connectNonBlocking( localPort, serverAddr,
                                       (uint16_t)serverPort ) ) {
            fprintf( stderr, "Could not connect to %s:%d\n",
                     serverHost, serverPort );
            lmchatReleaseSocket( &sock );
            return 0;
        }

        while ( 1 ) {
            if ( stopFlag ) {
                fprintf( stderr, "Aborted.\n" );
                lmchatReleaseSocket( &sock );
                return 0;
            }
            PACKET_PROCESS_MULT( 5 );
            Tcp::drivePackets( );
            Arp::driveArp( );

            if ( sock->isConnectComplete( ) ) break;

            if ( sock->isClosed( ) ||
                 Timer_diff( connStart, TIMER_GET_CURRENT( ) ) >
                     TIMER_MS_TO_TICKS( LMCHAT_CONNECT_TIMEOUT ) ) {
                fprintf( stderr, "Could not connect to %s:%d\n",
                         serverHost, serverPort );
                lmchatReleaseSocket( &sock );
                return 0;
            }
        }
    }

    printf( "Thinking...\n" );
    fflush( stdout );

    /* ----- Send request -------------------------------------------------- */
    {
        int sent  = 0;
        int total = reqLen;
        while ( sent < total ) {
            if ( stopFlag ) goto cleanup;
            PACKET_PROCESS_MULT( 5 );
            Arp::driveArp( );
            Tcp::drivePackets( );
            int chunk = sock->send( (uint8_t *)(httpReq + sent),
                                    (uint16_t)(total - sent) );
            if ( chunk < 0 ) {
                fprintf( stderr, "Send error.\n" );
                goto cleanup;
            }
            sent += chunk;
        }
    }

    /* ----- Receive response --------------------------------------------- */
    /* Timer_diff(end-start): uint32 wrap-safe for session-scale waits (see HTGET) */
    recvLen        = 0;
    recvWaitStart  = TIMER_GET_CURRENT( );
    lastDataTick   = recvWaitStart;

    while ( 1 ) {
        if ( stopFlag ) goto cleanup;
        PACKET_PROCESS_MULT( 5 );
        Arp::driveArp( );
        Tcp::drivePackets( );

        clockTicks_t now = TIMER_GET_CURRENT( );

        if ( sock->recvDataWaiting( ) ) {
            int space = RECV_BUF_SIZE - recvLen;
            if ( space <= 0 ) break;
            int16_t got = sock->recv( (uint8_t *)(recvBuf + recvLen),
                                      (uint16_t)space );
            if ( got > 0 ) {
                recvLen += got;
                lastDataTick = now;
            }
        }

        if ( sock->isRemoteClosed( ) || sock->isClosed( ) ) break;

        now = TIMER_GET_CURRENT( );
        if ( recvLen == 0 ) {
            if ( Timer_diff( recvWaitStart, now ) >
                 TIMER_MS_TO_TICKS( LMCHAT_RECV_TIMEOUT ) ) {
                fprintf( stderr, "Receive timeout (waiting for reply).\n" );
                goto cleanup;
            }
        }
        else {
            if ( Timer_diff( lastDataTick, now ) >
                 TIMER_MS_TO_TICKS( LMCHAT_IDLE_TIMEOUT ) ) {
                fprintf( stderr, "Receive timeout (idle).\n" );
                goto cleanup;
            }
        }
    }

    if ( recvLen == 0 ) {
        fprintf( stderr, "No data received.\n" );
        goto cleanup;
    }

    /* ----- Parse and print ---------------------------------------------- */
    if ( parseAndPrint( &assistantReply ) ) {
        rc = 1;
        logAssistantReply( assistantReply );
    }

cleanup:
    lmchatReleaseSocket( &sock );
    return rc;
}

/* -------------------------------------------------------------------------
   Interactive chat loop
   ---------------------------------------------------------------------- */
static void interactiveMode( void ) {
    static char inputLine[MAX_MSG_LEN];

    printf( "Interactive mode  (type 'quit', 'exit', or 'bye' to leave)\n" );
    printf( "Model: %s  Server: %s:%d\n\n", modelName, serverHost, serverPort );

    while ( !stopFlag ) {
        printf( "You> " );
        fflush( stdout );

        if ( fgets( inputLine, sizeof(inputLine), stdin ) == NULL ) break;

        /* Strip trailing newline */
        {
            int len = (int)strlen( inputLine );
            while ( len > 0 &&
                    (inputLine[len-1] == '\n' || inputLine[len-1] == '\r') )
                inputLine[--len] = '\0';
        }

        if ( inputLine[0] == '\0' ) continue;

        if ( strcmp( inputLine, "quit" ) == 0 ||
             strcmp( inputLine, "exit" ) == 0 ||
             strcmp( inputLine, "bye"  ) == 0 ) break;

        printf( "AI>  " );
        fflush( stdout );

        doRequest( inputLine );
    }

    printf( "\nGoodbye.\n" );
}

/* -----------------------------------------------------------------------------
   Diagnostics for MTCPCFG (same fopen("r") idea as Utils::parseEnv start of
   mtcp/TCPLIB/UTILS.CPP).  Set LMCHAT_CFG_PROBE=Y before run for verbose probe.
   -------------------------------------------------------------------------- */
static int lmchatOpenSettingsReadOnly( const char *path ) {
    FILE *f = fopen( path, "r" );
    if ( f == NULL ) return -1;
    fclose( f );
    return 0;
}

static void lmchatProbeMtcpCfgIfRequested( void ) {
    char *probe = getenv( "LMCHAT_CFG_PROBE" );
    if ( probe == NULL || probe[0] == '\0' ) return;

    fprintf( stderr, "lmchat: LMCHAT_CFG_PROBE (opens like Utils::parseEnv).\n" );
    char *path = getenv( "MTCPCFG" );
    if ( path == NULL || path[0] == '\0' ) {
        fprintf( stderr, "  MTCPCFG is unset.\n" );
        return;
    }
    fprintf( stderr, "  MTCPCFG=%s\n", path );
    fprintf( stderr, "  fopen(MTCPCFG,\"r\"): %s\n",
             lmchatOpenSettingsReadOnly( path ) ? "FAILED" : "ok" );
}

/* If parseEnv failed, say whether DOS can still open the path (helps separate
 * "bad path / media" from "file present but rejected by mTCP parser").       */
static void lmchatExplainFailedParseEnv( void ) {
    char *path = getenv( "MTCPCFG" );
    if ( path == NULL || path[0] == '\0' ) return;

    if ( lmchatOpenSettingsReadOnly( path ) == 0 )
        fprintf( stderr,
                  "lmchat: MTCPCFG file opens OK; failure is not fopen"
                  " (check mTCP lines above).\n" );
    else
        fprintf( stderr,
                  "lmchat: fopen(MTCPCFG) failed for: %s\n", path );
}

/* -------------------------------------------------------------------------
   main
   ---------------------------------------------------------------------- */
int main( int argc, char *argv[] ) {
    char *filtered[MAX_FILTERED_ARGS];
    char *logpath = NULL;
    int   nf;
    int   interactMode = 0;
    char *initialPrompt = NULL;

    nf = filter_args( argc, argv, filtered, &logpath );
    if ( nf < 0 ) {
        printBanner( );
        fprintf( stderr,
                 "usage: lmchat [-o logfile] <host> <port> <model> [prompt|-i]\n"
                 "  -o logfile   truncate at start; each reply appended (real newlines)\n"
                 "  e.g. lmchat -o out.log 192.168.146.62 1234 ibm/granite-3b \"Hi!\"\n"
                 "  e.g. lmchat -o out.log 192.168.146.62 1234 ibm/granite-3b -i\n" );
        return 1;
    }

    if ( nf < 3 ) {
        printBanner( );
        fprintf( stderr,
                 "usage: lmchat [-o logfile] <host> <port> <model> [prompt|-i]\n"
                 "  e.g. lmchat 192.168.146.62 1234 ibm/granite-3b \"Hi!\"\n"
                 "  e.g. lmchat 192.168.146.62 1234 ibm/granite-3b -i\n" );
        return 1;
    }

    if ( nf > 4 ) {
        printBanner( );
        fprintf( stderr, "too many arguments (quote multi-word prompt)\n" );
        return 1;
    }

    strncpy( serverHost, filtered[0], sizeof(serverHost) - 1 );
    serverHost[sizeof(serverHost) - 1] = '\0';
    serverPort = atoi( filtered[1] );
    strncpy( modelName, filtered[2], sizeof(modelName) - 1 );
    modelName[sizeof(modelName) - 1] = '\0';

    if ( nf == 4 ) {
        if ( strcmp( filtered[3], "-i" ) == 0 ) {
            interactMode = 1;
        } else {
            initialPrompt = filtered[3];
        }
    }

    if ( serverPort <= 0 || serverPort > 65535 ) {
        printBanner( );
        fprintf( stderr, "Invalid port: %s\n", filtered[1] );
        return 1;
    }

    printBanner( );

    /* ----- Initialise mTCP (same order as mtcp/APPS/HTGET/HTGET.CPP) ----- */
    lmchatProbeMtcpCfgIfRequested( );

    if ( Utils::parseEnv( ) != 0 ) {
        lmchatExplainFailedParseEnv( );
        return 2;
    }

    /* PACKETINT from MTCPCFG (parsed in Utils::parseEnv; see Parm_PacketInt) */
    fprintf( stderr,
             "Driver at:0x%02X\n\n",
             (unsigned int) Utils::getPacketInt( ) );

    /* initStack(tcpSockets, tcpXmitBuffers, ...): see mtcp/TCPLIB/UTILS.CPP.
       1,TCP_SOCKET_RING_SIZE matches mtcp/APPS/HTGET/HTGET.CPP.  First arg is
       TcpSocketMgr::init pool size (lmchat uses one socket at a time).  Second is
       TcpBuffer::init count; TCP_SOCKET_RING_SIZE comes from GLOBAL.CFG via
       lmchat.cfg (default 4 in mtcp/TCPINC/GLOBAL.CFG). */
    if ( Utils::initStack( 1, TCP_SOCKET_RING_SIZE,
                           ctrlBreakHandler, ctrlBreakHandler ) ) {
        fprintf( stderr,
                 "Error: could not initialise mTCP TCP/IP stack.\n"
                 "(Packet driver interrupt / memory - see MTCPCFG file.)\n" );
        return 2;
    }

    /* Receive buffer lives on Watcom far heap (malloc); shrinks BSS in DGROUP. */
    recvBuf = (char *)malloc( RECV_BUF_SIZE + 1 );
    if ( recvBuf == NULL ) {
        fprintf( stderr, "Error: out of memory allocating receive buffer.\n" );
        Utils::endStack( );
        return 2;
    }

    if ( logpath != NULL ) {
        sessionLog = fopen( logpath, "wb" );
        if ( sessionLog == NULL ) {
            fprintf( stderr, "Could not open log file: %s\n", logpath );
            free( recvBuf );  recvBuf = NULL;
            Utils::endStack( );
            return 1;
        }
    }

    /* ----- Run ----------------------------------------------------------- */
    if ( initialPrompt != NULL ) {
        printf( "AI>  " );
        fflush( stdout );
        doRequest( initialPrompt );
    }

    if ( interactMode ) {
        interactiveMode( );
    } else if ( initialPrompt == NULL ) {
        if ( sessionLog != NULL ) {
            fclose( sessionLog );
            sessionLog = NULL;
        }
        free( recvBuf );  recvBuf = NULL;
        Utils::endStack( );
        fprintf( stderr,
                 "No prompt given.  Use -i for interactive mode or supply a prompt.\n" );
        return 1;
    }

    if ( sessionLog != NULL ) {
        fclose( sessionLog );
        sessionLog = NULL;
    }

    /* ----- Shut down mTCP ----------------------------------------------- */
    free( recvBuf );  recvBuf = NULL;
    Utils::endStack( );
    return 0;
}
