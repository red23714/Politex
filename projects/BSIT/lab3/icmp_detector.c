/* BSIT. Лабораторная работа 3. Вариант 2 - ICMP-туннель.
 * Детектор ICMP-туннеля (ВМ №1, роль инженера по сетевой безопасности).
 *
 * Работает только с сетевыми пакетами: перехватывает ICMP через raw-socket.
 *   Windows: SOCK_RAW/IPPROTO_IP + SIO_RCVALL - копии всех IP-пакетов
 *   интерфейса (и входящие, и исходящие видны на узле).
 *   Linux (для локальной проверки логики): SOCK_RAW/IPPROTO_ICMP.
 *
 * Признаки туннеля:
 *   Сигнатурный (содержимое пакета): в поле данных ICMP Echo первые
 *   4 байта равны константе "TUN2" - формат заголовка конкретной
 *   реализации туннеля из данной работы (см. common.h).
 *
 *   Поведенческий (характер обмена): серия эхо-запросов к одному узлу
 *   с большим полем данных - не менее TUN_MIN_DATA_PKTS эхо-запросов
 *   за TUN_WINDOW_MS мс, каждый с полем данных >= TUN_MIN_DATA_LEN байт.
 *   У обычного ping поле данных по умолчанию 32 байта, поэтому контрольный
 *   обмен окно не заполняет.
 *
 * Условие регистрации туннеля: сигнатура И поведенческое условие
 * (оба признака одновременно - большое число длинных пакетов встречается
 * и у легитимных программ, поэтому одного из них недостаточно).
 *
 * При срабатывании:
 *   - выводит время события и IP-адреса участников,
 *   - блокирует ICMP-обмен ВМ №1 с узлом туннеля:
 *       Windows: netsh advfirewall firewall add rule (dir=out, icmpv4)
 *       Linux (проверка логики): iptables -I OUTPUT -p icmp -d <ip> -j DROP
 *
 * Запуск (от имени администратора):
 *   icmp_detector.exe            (Windows, все интерфейсы)
 */
#include "common.h"

#define TUN_MIN_DATA_LEN   64      /* байт: «длинное» поле данных */
#define TUN_MIN_DATA_PKTS  6       /* пакетов в окне */
#define TUN_WINDOW_MS      10000   /* окно поведения, мс */

/* ---- скользящее окно поведенческого признака ---- */
typedef struct {
    uint32_t peer;
    long     stamps[TUN_MIN_DATA_PKTS];
    int      count;
} peer_stat;

static peer_stat g_peers[8];
static uint32_t g_blocked[8];      /* узлы, для которых правило уже создано */

/* заполнить список блокировок сентинелом (INADDR_NONE) */
static void blocked_init(void)
{
    int i;
    for (i = 0; i < 8; i++)
        g_blocked[i] = 0xFFFFFFFFu;    /* INADDR_NONE */
}

static int already_blocked(uint32_t peer)
{
    int i;
    for (i = 0; i < 8; i++)
        if (g_blocked[i] == peer)
            return 1;
    return 0;
}

static void mark_blocked(uint32_t peer)
{
    int i;
    for (i = 0; i < 8; i++)
        if (g_blocked[i] == 0xFFFFFFFFu) { g_blocked[i] = peer; return; }
}

/* запомнить пакет; вернуть 1, если условие поведения выполнено */
static int peer_note(uint32_t peer, long t, int datalen)
{
    peer_stat *st = NULL;
    int i, j, keep;

    for (i = 0; i < 8; i++) {
        if (g_peers[i].peer == peer) { st = &g_peers[i]; break; }
        if (g_peers[i].peer == 0) {
            g_peers[i].peer = peer;
            st = &g_peers[i];
            st->count = 0;
            break;
        }
    }
    if (!st)
        return 0;                     /* слишком много узлов - пропускаем */

    if (datalen < TUN_MIN_DATA_LEN) {
        /* короткие пакеты (обычный ping) окно не заполняют */
        st->count = 0;
        return 0;
    }
    keep = 0;
    for (j = 0; j < st->count; j++)
        if (t - st->stamps[j] <= TUN_WINDOW_MS)
            st->stamps[keep++] = st->stamps[j];
    st->count = keep;

    if (st->count < TUN_MIN_DATA_PKTS) {
        st->stamps[st->count++] = t;
        return 0;
    }
    return 1;                          /* условие выполнено */
}

/* ---- блокировка средствами брандмауэра ---- */
static void fw_block(uint32_t peer_ip)
{
    char cmd[512], ipstr[32], tbuf[32];
    ip_to_string(peer_ip, ipstr, sizeof ipstr);
    now_string(tbuf, sizeof tbuf);

#ifdef _WIN32
    {
        STARTUPINFOA si;
        PROCESS_INFORMATION pi;
        DWORD code = 0;
        /* правило для исходящих соединений: ICMP IPv4 на адрес узла туннеля */
        snprintf(cmd, sizeof cmd,
            "netsh advfirewall firewall add rule "
            "name=\"BSIT3 ICMP Tunnel Block %s\" "
            "dir=out action=block protocol=icmpv4 remoteip=%s",
            ipstr, ipstr);
        printf("[%s] Создание правила брандмауэра:\n  %s\n", tbuf, cmd);
        ZeroMemory(&si, sizeof si);
        si.cb = sizeof si;
        ZeroMemory(&pi, sizeof pi);
        if (!CreateProcessA(NULL, cmd, NULL, NULL, FALSE,
                            CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
            fprintf(stderr, "Не удалось запустить netsh (ошибка %lu)\n",
                    (unsigned long)GetLastError());
            return;
        }
        WaitForSingleObject(pi.hProcess, 15000);
        GetExitCodeProcess(pi.hProcess, &code);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        printf("[%s] netsh завершён с кодом %lu - ICMP на %s заблокирован\n",
               tbuf, (unsigned long)code, ipstr);
    }
#else
    /* локальная проверка логики на Linux */
    snprintf(cmd, sizeof cmd,
             "iptables -I OUTPUT -p icmp -d %s -j DROP", ipstr);
    printf("[%s] Блокировка (iptables): %s\n", tbuf, cmd);
    if (system(cmd) != 0)
        fprintf(stderr, "iptables завершился с ошибкой\n");
#endif
}

/* ---- разбор принятого пакета ----
 * Возвращает 1, если это ICMP Echo с сигнатурой туннеля.
 * В UDP-режиме (тест без root) пакет начинается с имитации
 * ICMP-заголовка (type, code, id, seq, cksum), без IP. */
static int analyze_packet(const uint8_t *ip, int len,
                          uint32_t *src_ip, uint8_t *icmp_type,
                          int *datalen)
{
#ifdef TUN_TRANSPORT_UDP
    (void)src_ip;
    if (len < 8)
        return 0;
    *icmp_type = ip[0];
    if (ip[0] != 8 && ip[0] != 0)
        return 0;
    *datalen = len - 8;
    return len >= 8 + TUN_MAGIC_LEN &&
           memcmp(ip + 8, TUN_MAGIC, TUN_MAGIC_LEN) == 0;
#else
    int ihl, iclen;
    const uint8_t *ic;

    if (len < 28 || (ip[0] >> 4) != 4 || ip[9] != 1)
        return 0;                          /* не ICMPv4 */
    ihl = (ip[0] & 0x0f) * 4;
    ic = ip + ihl;
    iclen = len - ihl;
    if (iclen < 8)
        return 0;
    *src_ip = *(const uint32_t *)(ip + 12);
    *icmp_type = ic[0];
    if (ic[0] != 8 && ic[0] != 0)
        return 0;                          /* не эхо-сообщение */
    *datalen = iclen - 8;
    /* сигнатурный признак: магия в начале поля данных */
    return iclen >= 8 + TUN_MAGIC_LEN &&
           memcmp(ic + 8, TUN_MAGIC, TUN_MAGIC_LEN) == 0;
#endif
}

int main(int argc, char **argv)
{
    SOCK_T s;
    long start = mono_ms();
    (void)argc; (void)argv;

    /* printf через трубы (в тестах) должен печатать сразу */
    setvbuf(stdout, NULL, _IONBF, 0);
    blocked_init();

    if (sock_init() != 0) {
        fprintf(stderr, "Не удалось инициализировать Winsock\n");
        return 1;
    }

#ifdef _WIN32
    /* raw IP-socket + promiscuous приём: видим все пакеты интерфейса */
    s = socket(AF_INET, SOCK_RAW, IPPROTO_IP);
    if (s == SOCK_INVALID) {
        fprintf(stderr, "Не удалось создать raw-socket (ошибка %d).\n"
                        "Запустите от имени администратора.\n", LAST_ERR);
        return 1;
    }
    {
        /* SIO_RCVALL требует привязки сокета к локальному IP интерфейса.
         * IP можно передать аргументом, иначе берём по имени хоста. */
        char hostip[64] = "";
        struct sockaddr_in sa;
        DWORD bytes;
        if (argc > 1) {
            strncpy(hostip, argv[1], sizeof hostip - 1);
            hostip[sizeof hostip - 1] = 0;
        } else {
            DWORD sz = sizeof hostip;
            if (gethostname(hostip, sz - 1) != 0)
                hostip[0] = 0;
        }
        memset(&sa, 0, sizeof sa);
        sa.sin_family = AF_INET;
        sa.sin_port = 0;
        if (hostip[0])
            sa.sin_addr.s_addr = ip_from_string(hostip);
        if (sa.sin_addr.s_addr == 0)
            sa.sin_addr.s_addr = INADDR_ANY;
        if (bind(s, (struct sockaddr *)&sa, sizeof sa) != 0) {
            fprintf(stderr, "bind не выполнен (ошибка %d)\n",
                    WSAGetLastError());
            return 1;
        }
        {
            DWORD opt = RCVALL_ON;
            if (WSAIoctl(s, SIO_RCVALL, &opt, sizeof opt,
                         NULL, 0, &bytes, NULL, NULL) != 0) {
                fprintf(stderr, "SIO_RCVALL не выполнен (ошибка %d)\n",
                        WSAGetLastError());
                return 1;
            }
        }
        {
            char lip[32];
            ip_to_string(sa.sin_addr.s_addr, lip, sizeof lip);
            printf("Прослушивание интерфейса %s\n", lip);
        }
    }
#else
    s = raw_icmp_socket();
    if (s == SOCK_INVALID) {
        fprintf(stderr, "Не удалось создать raw-socket (ошибка %d)\n", errno);
        return 1;
    }
#ifdef TUN_TRANSPORT_UDP
    /* UDP-режим: детектор слушает оба порта (request+reply) - 47101 */
    {
        struct sockaddr_in sa;
        memset(&sa, 0, sizeof sa);
        sa.sin_family = AF_INET;
        sa.sin_addr.s_addr = INADDR_ANY;
        sa.sin_port = htons(47101);
        if (bind(s, (struct sockaddr *)&sa, sizeof sa) != 0) {
            fprintf(stderr, "bind 47101 не выполнен (errno %d)\n", errno);
            return 1;
        }
        printf("UDP-режим: прослушивание порта 47101\n");
    }
#endif
#endif

    printf("Детектор ICMP-туннеля запущен.\n");
    printf("  Сигнатура:    магия \"TUN2\" в начале поля данных ICMP Echo\n");
    printf("  Поведение:    >= %d эхо-запросов с полем >= %d байт за %d мс "
           "к одному узлу\n", TUN_MIN_DATA_PKTS, TUN_MIN_DATA_LEN,
           TUN_WINDOW_MS);
    printf("  Условие:      оба признака одновременно\n");
    printf("Ожидание пакетов... (Ctrl+C - выход)\n");

    for (;;) {
        uint8_t buf[2048];
        struct sockaddr_in from;
        socklen_t flen = sizeof from;
        int n = (int)recvfrom(s, (char *)buf, sizeof buf, 0,
                              (struct sockaddr *)&from, &flen);
        if (n <= 0)
            continue;

        {
            uint32_t src = 0;
            uint8_t icmptype = 0;
            int datalen = 0;
            if (!analyze_packet(buf, n, &src, &icmptype, &datalen))
                continue;              /* не туннельный пакет */

            {
                char srcstr[32], tbuf[32];
                long t = mono_ms();
                ip_to_string(src, srcstr, sizeof srcstr);
                printf("[%ld s] Сигнатура \"TUN2\": ICMP type=%u от %s, "
                       "поле данных %d байт\n",
                       (t - start) / 1000, icmptype, srcstr, datalen);

                /* решение: сигнатура + поведение */
                if (peer_note(src, t, datalen) && !already_blocked(src)) {
                    now_string(tbuf, sizeof tbuf);
                    printf("\n[%s] *** ОБНАРУЖЕН ICMP-ТУННЕЛЬ ***\n", tbuf);
                    printf("  Сигнатурный признак:  магия \"TUN2\" в поле "
                           "данных ICMP Echo\n");
                    printf("  Поведенческий признак: >= %d запросов с полем "
                           ">= %d байт за %d мс\n",
                           TUN_MIN_DATA_PKTS, TUN_MIN_DATA_LEN,
                           TUN_WINDOW_MS);
                    printf("  Участники: ВМ №1 <-> %s (ICMP)\n", srcstr);
                    mark_blocked(src);
                    fw_block(src);
                    printf("  Продолжение анализа.\n\n");
                }
            }
        }
    }

    sock_close(s);
    sock_done();
    return 0;
}
