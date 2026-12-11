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
#ifdef _WIN32
#include <iphlpapi.h>   /* GetAdaptersAddresses, SIO_RCVALL требует bind к IP */
#endif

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
        /* короткие пакеты (ACK/HELLO туннеля, обычный ping) в окно
         * не засчитываются, но и не сбрасывают его: в туннельном
         * обмене между «длинными» чанками постоянно ходят ACK
         * по 16 байт, и сброс не дал бы окну заполниться */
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

/* запустить команду и дождаться завершения.
 * Возвращает код выхода или -1, если запустить не удалось. */
static int run_cmd_wait(const char* cmdline)
{
#ifdef _WIN32
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    DWORD code = 0;
    ZeroMemory(&si, sizeof si);
    si.cb = sizeof si;
    ZeroMemory(&pi, sizeof pi);
    if (!CreateProcessA(NULL, (LPSTR)cmdline, NULL, NULL, FALSE,
                        CREATE_NO_WINDOW, NULL, NULL, &si, &pi))
        return -1;
    WaitForSingleObject(pi.hProcess, 15000);
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return (int)code;
#else
    return system(cmdline);
#endif
}

#ifdef _WIN32
/* проверить, что правило реально присутствует в брандмауэре.
 * Вывод "netsh show rule" пишем во временный файл и ищем в нём имя
 * правила: не полагаемся на код выхода netsh и не зависим от языка
 * вывода. 1 - найдено, 0 - не найдено, -1 - проверить не удалось. */
static int fw_rule_exists(const char* ipstr)
{
    char cmd[700], path[MAX_PATH + 64], tmpdir[MAX_PATH];
    char line[512];
    FILE* f;
    int found = 0;
    if (!GetTempPathA(sizeof tmpdir, tmpdir))
        return -1;
    snprintf(path, sizeof path, "%sbsit3_rule_check.txt", tmpdir);
    snprintf(cmd, sizeof cmd,
        "cmd /c netsh advfirewall firewall show rule "
        "name=\"BSIT3 ICMP Tunnel Block %s\" > \"%s\" 2>&1",
        ipstr, path);
    if (run_cmd_wait(cmd) < 0)
        return -1;
    f = fopen(path, "r");
    if (!f)
        return -1;
    while (fgets(line, sizeof line, f))
        if (strstr(line, "BSIT3 ICMP Tunnel Block")) { found = 1; break; }
    fclose(f);
    DeleteFileA(path);
    return found;
}
#endif

static void fw_block(uint32_t peer_ip)
{
    char ipstr[32], tbuf[32];
    ip_to_string(peer_ip, ipstr, sizeof ipstr);
    now_string(tbuf, sizeof tbuf);

#ifdef _WIN32
    {
        char cmd[600];
        /* правило в обоих направлениях: туннель обрывается, если
         * заблокирован хотя бы один из них (исходящий режет чанки и
         * ACK жертвы, входящий - команды C2) */
        const char* dirs[] = { "out", "in" };
        int d;
        for (d = 0; d < 2; d++) {
            int code;
            snprintf(cmd, sizeof cmd,
                "netsh advfirewall firewall add rule "
                "name=\"BSIT3 ICMP Tunnel Block %s\" "
                "dir=%s action=block protocol=icmpv4 remoteip=%s",
                ipstr, dirs[d], ipstr);
            printf("[%s] Создание правила брандмауэра (dir=%s):\n  %s\n",
                   tbuf, dirs[d], cmd);
            code = run_cmd_wait(cmd);
            if (code < 0)
                fprintf(stderr, "Не удалось запустить netsh (ошибка %lu)\n",
                        (unsigned long)GetLastError());
            else
                printf("[%s] netsh завершён с кодом %d\n", tbuf, code);
        }
        /* факт наличия правила проверяем, а не предполагаем: правило
         * добавляется в хранилище даже при выключенном брандмауэре,
         * но тогда оно не действует */
        {
            int exists = fw_rule_exists(ipstr);
            if (exists == 1)
                printf("[%s] Проверка: правило найдено в брандмауэре.\n",
                       tbuf);
            else if (exists == 0)
                printf("[%s] ВНИМАНИЕ: правило не найдено после создания!"
                       "\n  Детектор запущен от имени администратора?\n",
                       tbuf);
            else
                printf("[%s] Наличие правила проверить не удалось.\n", tbuf);
        }
        printf("[%s] ICMP-обмен с %s заблокирован (исходящий и входящий)\n",
               tbuf, ipstr);
    }
#else
    /* локальная проверка логики на Linux */
    {
        char cmd[512];
        snprintf(cmd, sizeof cmd,
                 "iptables -I OUTPUT -p icmp -d %s -j DROP", ipstr);
        printf("[%s] Блокировка (iptables): %s\n", tbuf, cmd);
        if (run_cmd_wait(cmd) != 0)
            fprintf(stderr, "iptables завершился с ошибкой\n");
    }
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
    uint32_t sa_local_ip = 0;   /* IP прослушиваемого интерфейса */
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
        if (sa.sin_addr.s_addr == 0) {
            /* IP не задан или неверный: берём первый локальный IPv4
             * через GetAdaptersAddresses - bind на INADDR_ANY для
             * SIO_RCVALL даёт ошибку 10022 (WSAEINVAL). */
            ULONG buf_sz = 16 * 1024;
            IP_ADAPTER_ADDRESSES *aa = (IP_ADAPTER_ADDRESSES *)
                malloc(buf_sz);
            if (aa) {
                ULONG r = GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_ANYCAST |
                                               GAA_FLAG_SKIP_MULTICAST |
                                               GAA_FLAG_SKIP_DNS_SERVER,
                                               NULL, aa, &buf_sz);
                if (r == ERROR_BUFFER_OVERFLOW) {
                    free(aa);
                    aa = (IP_ADAPTER_ADDRESSES *)malloc(buf_sz);
                    r = aa ? GetAdaptersAddresses(AF_INET,
                                  GAA_FLAG_SKIP_ANYCAST |
                                  GAA_FLAG_SKIP_MULTICAST |
                                  GAA_FLAG_SKIP_DNS_SERVER,
                                  NULL, aa, &buf_sz) : ERROR_NOT_ENOUGH_MEMORY;
                }
                if (r == NO_ERROR) {
                    for (IP_ADAPTER_ADDRESSES *p = aa; p; p = p->Next) {
                        if (p->OperStatus != IfOperStatusUp || p->IfType == IF_TYPE_SOFTWARE_LOOPBACK)
                            continue;
                        for (IP_ADAPTER_UNICAST_ADDRESS *u = p->FirstUnicastAddress;
                             u; u = u->Next) {
                            if (u->Address.lpSockaddr &&
                                u->Address.lpSockaddr->sa_family == AF_INET) {
                                struct sockaddr_in *in =
                                    (struct sockaddr_in *)u->Address.lpSockaddr;
                                sa.sin_addr = in->sin_addr;
                                ip_to_string(sa.sin_addr.s_addr, hostip,
                                             sizeof hostip);
                                printf("IP не задан: выбран интерфейс "
                                       "\"%S\" (%s)\n",
                                       p->FriendlyName, hostip);
                                break;
                            }
                        }
                        if (sa.sin_addr.s_addr != 0)
                            break;
                    }
                }
                free(aa);
            }
        }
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
        sa_local_ip = sa.sin_addr.s_addr;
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
            uint32_t src = 0, peer = 0;
            uint8_t icmptype = 0;
            int datalen = 0;
            if (!analyze_packet(buf, n, &src, &icmptype, &datalen))
                continue;              /* не туннельный пакет */

            /* поведенческий признак считаем по удалённому узлу:
             * SIO_RCVALL показывает и входящие, и исходящие пакеты,
             * у исходящих src = собственный IP, узел туннеля - в поле
             * назначения IP-заголовка (buf+16) */
            if (src == sa_local_ip)
                peer = *(const uint32_t *)(buf + 16);
            else
                peer = src;

            {
                char srcstr[32], tbuf[32];
                long t = mono_ms();
                ip_to_string(peer, srcstr, sizeof srcstr);
                printf("[%ld s] Сигнатура \"TUN2\": ICMP type=%u, узел %s, "
                       "поле данных %d байт\n",
                       (t - start) / 1000, icmptype, srcstr, datalen);

                /* решение: сигнатура + поведение */
                if (peer_note(peer, t, datalen) && !already_blocked(peer)) {
                    now_string(tbuf, sizeof tbuf);
                    printf("\n[%s] *** ОБНАРУЖЕН ICMP-ТУННЕЛЬ ***\n", tbuf);
                    printf("  Сигнатурный признак:  магия \"TUN2\" в поле "
                           "данных ICMP Echo\n");
                    printf("  Поведенческий признак: >= %d запросов с полем "
                           ">= %d байт за %d мс\n",
                           TUN_MIN_DATA_PKTS, TUN_MIN_DATA_LEN,
                           TUN_WINDOW_MS);
                    printf("  Участники: ВМ №1 <-> %s (ICMP)\n", srcstr);
                    mark_blocked(peer);
                    fw_block(peer);
                    printf("  Продолжение анализа.\n\n");
                }
            }
        }
    }

    sock_close(s);
    sock_done();
    return 0;
}
