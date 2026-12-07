# BSIT. Лабораторная работа 3. Вариант 2 - ICMP-туннель
CC      = x86_64-w64-mingw32-gcc
CFLAGS  = -std=c11 -O2 -Wall -Wextra -D_WIN32_WINNT=0x0601
LIBS    = -lws2_32 -ladvapi32

all: tunnel_client.exe tunnel_c2.exe icmp_detector.exe

tunnel_client.exe: tunnel_client.c common.c common.h
	$(CC) $(CFLAGS) tunnel_client.c common.c -o $@ $(LIBS)

tunnel_c2.exe: tunnel_c2.c common.c common.h
	$(CC) $(CFLAGS) tunnel_c2.c common.c -o $@ $(LIBS)

icmp_detector.exe: icmp_detector.c common.c common.h
	$(CC) $(CFLAGS) icmp_detector.c common.c -o $@ $(LIBS) -liphlpapi

# локальные тестовые сборки (Linux) для проверки логики без Windows
# TUN_TRANSPORT_UDP: транспорт через UDP-loopback (без root),
# логика протокола та же, что и в ICMP на Windows.
local: tun_client_local tun_c2_local tun_detector_local test_protocol

LOCAL_CFLAGS = -std=gnu11 -O2 -Wall -Wextra -DTUN_TRANSPORT_UDP

tun_client_local: tunnel_client.c common.c common.h
	gcc $(LOCAL_CFLAGS) tunnel_client.c common.c -o $@

tun_c2_local: tunnel_c2.c common.c common.h
	gcc $(LOCAL_CFLAGS) tunnel_c2.c common.c -o $@

tun_detector_local: icmp_detector.c common.c common.h
	gcc $(LOCAL_CFLAGS) icmp_detector.c common.c -o $@

test_protocol: test_protocol.c common.c common.h
	gcc -std=gnu11 -O2 -Wall -Wextra test_protocol.c common.c -o $@

clean:
	rm -f tunnel_client.exe tunnel_c2.exe icmp_detector.exe \
	      tun_client_local tun_c2_local tun_detector_local test_protocol

.PHONY: all local clean
