#
# lmchat makefile — same pattern as mTCP APPS/HTGET/MAKEFILE
# (Open Watcom wmake, large model, TCP objects from TCPLIB).
#
# Linux note: Brutman's sources use *.CPP / *.ASM; wlink lists lowercase
# *.obj.  Explicit rules + -fo=$@ keep names consistent on case-sensitive FS.
#
# Build (Docker):  wmake -f makefile MTCP_SRC=/build/mtcp
#

!ifndef MTCP_SRC
MTCP_SRC = ../../mtcp
!endif

tcp_h_dir = $(MTCP_SRC)/TCPINC/
tcp_c_dir = $(MTCP_SRC)/TCPLIB/
common_h_dir = $(MTCP_SRC)/INCLUDE

memory_model = -ml
# Shared flags (CFG_H must be `"name.cfg"` so `#include CFG_H` works — see TCPINC/PACKET.H).
# Kept in mtcp_wpp.opt so wpp reads quotes correctly (shell + makefile would mangle them).
wpp_flags = @mtcp_wpp.opt -i=$(tcp_h_dir) -i=$(common_h_dir) -i=.

tcpobjs = packet.obj arp.obj eth.obj ip.obj tcp.obj tcpsockm.obj udp.obj utils.obj dns.obj timer.obj ipasm.obj trace.obj
objs = lmchat.obj

all : clean lmchat.exe

clean : .symbolic
	rm -f lmchat.exe *.obj *.map *.err

packet.obj: $(tcp_c_dir)PACKET.CPP
	wpp $(wpp_flags) $(tcp_c_dir)PACKET.CPP -fo=$@

arp.obj: $(tcp_c_dir)ARP.CPP
	wpp $(wpp_flags) $(tcp_c_dir)ARP.CPP -fo=$@

eth.obj: $(tcp_c_dir)ETH.CPP
	wpp $(wpp_flags) $(tcp_c_dir)ETH.CPP -fo=$@

ip.obj: $(tcp_c_dir)IP.CPP
	wpp $(wpp_flags) $(tcp_c_dir)IP.CPP -fo=$@

tcp.obj: $(tcp_c_dir)TCP.CPP
	wpp $(wpp_flags) $(tcp_c_dir)TCP.CPP -fo=$@

tcpsockm.obj: $(tcp_c_dir)TCPSOCKM.CPP
	wpp $(wpp_flags) $(tcp_c_dir)TCPSOCKM.CPP -fo=$@

udp.obj: $(tcp_c_dir)UDP.CPP
	wpp $(wpp_flags) $(tcp_c_dir)UDP.CPP -fo=$@

utils.obj: $(tcp_c_dir)UTILS.CPP
	wpp $(wpp_flags) $(tcp_c_dir)UTILS.CPP -fo=$@

dns.obj: $(tcp_c_dir)DNS.CPP
	wpp $(wpp_flags) $(tcp_c_dir)DNS.CPP -fo=$@

timer.obj: $(tcp_c_dir)TIMER.CPP
	wpp $(wpp_flags) $(tcp_c_dir)TIMER.CPP -fo=$@

ipasm.obj: $(tcp_c_dir)IPASM.ASM
	wasm -0 $(memory_model) $(tcp_c_dir)IPASM.ASM -fo=$@

trace.obj: $(tcp_c_dir)TRACE.CPP
	wpp $(wpp_flags) $(tcp_c_dir)TRACE.CPP -fo=$@

lmchat.obj: lmchat.cpp jsmn.h
	wpp $(wpp_flags) lmchat.cpp -fo=$@

lmchat.exe : $(tcpobjs) $(objs)
	wlink system dos option map option eliminate option stack=4096 name $@ file {$(tcpobjs) $(objs)}
