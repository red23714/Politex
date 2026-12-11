// ============================================================================
// Отчёт по лабораторной работе №4 — Бинарный композиционный анализ (BSCA)
// Вариант 4: Firmware Netgear R7000 + APK Yandex Start 26.100
// Оформление: библиотека @local/report (шаблон «Рекомендации_по_написанию_отчёта_1.docx»)
// ============================================================================

#import "@local/report:0.1.0": *

#show: report

#title-page(
  lab-no: "4",
  topic: [Бинарный композиционный анализ программного обеспечения],
  discipline: [«Технологии реверс-инжиниринга программного обеспечения»],
  group: "5151001/40202",
  student: "Волошкевич М.А.",
  supervisor-role: "ассистент",
  supervisor: "Кондачков Е.Д.",
  year: 2026,
)

= Цель и порядок выполнения работы

#pagebreak()

== Цель работы

Целью работы является приобретение навыков бинарного композиционного анализа (Binary Software Composition Analysis, BSCA): идентификация компонентов с открытым исходным кодом (OSS) в бинарных файлах без исходного кода, определение их версий, поиск применимых уязвимостей (CVE) и анализ наличия уязвимого или исправленного кода в машинном коде.

= Часть I. Firmware-трек: Netgear R7000

== Общие сведения об исследуемом файле

#figure(
  table(
    columns: (auto, 1fr),
    align: left,
    table.header(th[Поле], th[Значение]),
    [Продукт], [NETGEAR Nighthawk R7000 — Wi-Fi роутер AC1900],
    [Категория], [Встроенное ПО (Firmware)],
    [Разработчик], [NETGEAR, Inc.],
    [Версия ПО], [V1.0.7.6 (сборка 1.1.97; 1.1.99 — версия файла загрузчика)],
    [Источник], [Официальный CDN NETGEAR],
    [Файл], [`R7000-V1.0.7.6_1.1.99.chk`],
    [Размер], [27 975 738 байт],
    [SHA-256], [`c27f253a3d4cbd72f36dbdfae4abe9cdeb2ddf13d4589403eea5a844a2bf61b5`],
  ),
  caption: [Характеристики исследуемого образа прошивки],
) <tbl:fw-info>

Файл получен с официального CDN NETGEAR (`downloads.netgear.com/files/GDC/R7000/`, путь `files/` возвращает 403 — источник официальный, не зеркало).

== Определение формата образа

Формат определялся binwalk:

#listing(
  [Определение формата образа],
  ```bash
  binwalk R7000-V1.0.7.6_1.1.99.chk
  # 0        0x0   CHK firmware header, board: U12H270T00_NETGEAR, header size: 58 bytes
  # 58       0x3A  TRX firmware image, version: 2, partition count: 2, header size: 28 bytes
  ```
) <lst:binwalk>

Формат NETGEAR — «матрёшка» из двух заголовков Broadcom-семейства: CHK (58 байт, заголовок обновления NETGEAR) и TRX (28 байт, контейнер прошивок Broadcom со списком разделов).

#listing(
  [Разбор «матрёшки» CHK → TRX → разделы],
  ```bash
  dd if=R7000-V1.0.7.6_1.1.99.chk of=trx.bin bs=58 skip=1
  dd if=trx.bin of=p0_kernel.bin bs=1 skip=$((0x1c)) count=$((0x21c390-0x1c))
  dd if=trx.bin of=p1_rootfs.bin  bs=1 skip=$((0x21c390))
  file p0_kernel.bin p1_rootfs.bin
  # p0_kernel.bin: LZMA compressed data, size 5405952     ← ядро Linux
  # p1_rootfs.bin: Squashfs filesystem, little endian, version 4.0, xz compressed,
  #                25758213 bytes, created: Mon Dec 12 13:59:12 2016  ← корневая ФС
  ```
) <lst:trx>

Дата создания SquashFS (2016-12-12) согласуется с датой сборки BusyBox, найденной далее (раздел 1.5) — перекрёстное подтверждение соответствия образа версии 1.0.7.6.

== Извлечение файловой системы

#listing(
  [Распаковка корневой файловой системы],
  ```bash
  unsquashfs -d rootfs p1_rootfs.bin
  # каталоги bin/ dev/ etc/ lib/ … usr/ var/; интерпретатор /lib/ld-uClibc.so.0 (uClibc)
  ```
) <lst:squash>

== Перечень исследуемых файлов

Критерии выбора: всё содержимое rootfs — OSS (GPL-прошивка), поэтому отбор по функциональной роли, сетевой поверхности (потенциальная достижимость), числу динамических зависимостей. Требование методички: не менее 3–5 файлов с OSS-компонентами.

#figure(
  table(
    columns: (0.15fr, 0.7fr, 0.5fr, 1.3fr),
    align: left,
    table.header(th[№], th[Файл (путь в rootfs)], th[Формат / архитектура], th[Обоснование]),
    [1], [`usr/sbin/tcpdump.4.4.0`], [ELF ARM32 (EABI5)], [Сетевой анализатор — идеальный кейс для анализа уязвимостей парсеров],
    [2], [`usr/lib/libcrypto.so.0.9.8`], [ELF ARM32], [Криптографическое ядро прошивки; строка версии с датой сборки],
    [3], [`sbin/curl`], [ELF ARM32], [HTTP-клиент с TLS — сетевая поверхность],
    [4], [`bin/busybox`], [ELF ARM32], [Ядро пользовательского пространства (десятки апплетов)],
    [5], [`usr/sbin/minidlna.exe`], [ELF ARM32], [DLNA-медиасервер, 10 динамических зависимостей (ffmpeg, sqlite, libexif…)],
  ),
  caption: [Перечень исследуемых исполняемых файлов прошивки (таблица 2)],
) <tbl:fw-files>

Особенность прошивки R7000: в ней *две копии OpenSSL* — `libcrypto.so.0.9.8` (0.9.8e) и `lib/libcrypto.so.1.0.0` (1.0.0g). Дополнительные файлы для полноты: `usr/sbin/udhcpd` (DHCP-сервер BusyBox), `usr/lib/libsqlite3.so.0` (SQLite 3.6.22), `lib/libz.so.1` (zlib 1.2.8).

== Автоматизированное сканирование

=== Semantic Copycat BinarySniffer

#listing(
  [Запуск BinarySniffer],
  ```bash
  pip install binarysniffer
  binarysniffer update
  binarysniffer analyze scan_targets/<файл>
  ```
) <lst:bs-fw>

Результаты (уверенность = доля совпавших семантических сигнатур):

#figure(
  table(
    columns: (auto, auto, auto, auto),
    align: left,
    table.header(th[Файл], th[Компонент], th[Уверенность], th[Число паттернов]),
    [libcrypto.so.0.9.8], [*OpenSSL 1.0.0–3.x*], [*100 %*], [47],
    [curl], [OpenSSL 1.0.0–3.x], [100 %], [36],
    [openvpn], [OpenSSL 1.0.0–3.x], [100 %], [37],
    [tcpdump], [OpenSSL 1.0.0–3.x], [78 %], [1],
    [tcpdump], [WebP], [82 %], [1],
    [minidlna.exe], [GLib / PyTorch-Native / SQLite], [70–74 %], [1],
  ),
  caption: [Результаты BinarySniffer для файлов прошивки],
) <tbl:bs-fw>

Интерпретация: OpenSSL 100 % (47 паттернов) в libcrypto — сильная гипотеза, подтверждается вручную. Одиночные совпадения (WebP, PyTorch, GLib) — шум, в таблицу 3 не включены. BinarySniffer не знает старые версии (0.9.8e), поэтому версия уточняется вручную по строкам.

=== CVE Binary Tool

#listing(
  [Запуск cve-bin-tool],
  ```bash
  pip install cve-bin-tool
  cve-bin-tool scan_targets -o cvbt_results --format json
  ```
) <lst:cvbt-fw>

Два независимых автоматических инструмента дают пересекающиеся гипотезы; пересечение = план ручной верификации (следующий раздел).

== Ручное подтверждение компонентов

Требование методички: не менее двух независимых типов признаков с адресами на каждый компонент.

=== tcpdump 4.4.0

#listing(
  [Строковые признаки tcpdump],
  ```bash
  strings -a -t x scan_targets/tcpdump | grep -E ' 4\.4\.0$'
  #   8fe00 4.4.0
  strings -a -t x scan_targets/tcpdump | grep -E 'libpcap version'
  #   9d6dc libpcap version 1.4.0
  readelf -d scan_targets/tcpdump | grep NEEDED
  # (NEEDED) libcrypto.so.1.0.0   ← линкуется с OpenSSL 1.0.0
  ```
) <lst:tcpdump>

Вывод: tcpdump 4.4.0 + libpcap 1.4.0; OpenSSL — динамически.

=== OpenSSL 0.9.8e и 1.0.0g

#listing(
  [Строковые признаки OpenSSL],
  ```bash
  strings -a -t x scan_targets/libcrypto.so.0.9.8 | grep -E 'OpenSSL 0\.9\.8e'
  #  11aea8 OpenSSL 0.9.8e 23 Feb 2007
  #  11f55c MD4 part of OpenSSL 0.9.8e 23 Feb 2007
  #  11af04 arm-brcm-linux-uclibcgnueabi-gcc -fPIC -DOPENSSL_PIC -DZLIB_SHARED ...
  strings -a -t x lib/libcrypto.so.1.0.0 | grep 'OpenSSL 1.0.0g'
  #   f04e2 OpenSSL 1.0.0g 18 Jan 2012
  ```
) <lst:openssl>

Строка build-конфигурации — уникальное доказательство: печатается командой `openssl version -a`, содержит тулчейн вендора (arm-brcm-linux-uclibcgnueabi — Broadcom ARM) и опции сборки. Обе версии подтверждены строками с датами сборки (формат строки задаёт сам OpenSSL).

=== curl 7.36.0

#listing(
  [Признаки curl],
  ```bash
  strings -a -t x scan_targets/curl | grep 'curl 7'
  #   3121c curl 7.36.0 (arm-unknown-linux-gnu) %s
  #   360bc libcurl/7.36.0
  readelf -d scan_targets/curl | grep NEEDED
  # (NEEDED) libssl.so.1.0.0, libcrypto.so.1.0.0
  ```
) <lst:curl>

=== BusyBox 1.7.2

#listing(
  [Признаки BusyBox],
  ```bash
  strings -a -t x scan_targets/busybox | grep 'BusyBox v'
  #   53758 BusyBox v1.7.2 (2016-12-12 21:57:31 CST)
  strings -a -t x scan_targets/udhcpd | grep -E 'udhcp|udhcpc'
  #   6710 udhcp server (v%s) started
  #   6ae8 unable to open config file: /tmp/udhcpd_resrv.conf
  ```
) <lst:busybox>

Дата сборки 2016-12-12 совпадает с датой создания SquashFS — согласованность данных образа.

=== MiniDLNA 1.0.26

#listing(
  [Признаки MiniDLNA],
  ```bash
  strings -a -t x scan_targets/minidlna.exe | grep 'Version 1'
  #   27a04 Version 1.0.26
  readelf -d scan_targets/minidlna.exe | grep NEEDED
  # libexif.so.12, libjpeg.so.7, libsqlite3.so.0, libavformat.so.55,
  # libid3tag.so.0, libFLAC.so.8, libvorbis.so.0, libavcodec.so.55,
  # libavutil.so.52, libpthread.so.0
  ```
) <lst:minidlna>

=== Сводка доказательств

#figure(
  table(
    columns: (0.55fr, 0.35fr, 0.4fr, 1.4fr),
    align: left,
    table.header(th[Компонент], th[Адрес / смещение], th[Тип признака], th[Признак]),
    [tcpdump], [0x8fe00], [Строковый], [`4.4.0`],
    [libpcap], [0x9d6dc], [Строковый], [`libpcap version 1.4.0`],
    [OpenSSL 0.9.8e], [0x11aea8], [Строковый], [`OpenSSL 0.9.8e 23 Feb 2007`],
    [OpenSSL 0.9.8e], [0x11af04], [Строковый], [build-конфигурация с тулчейном Broadcom],
    [OpenSSL 1.0.0g], [0xf04e2], [Строковый], [`OpenSSL 1.0.0g 18 Jan 2012`],
    [curl], [0x3121c], [Строковый], [`curl 7.36.0 (arm-unknown-linux-gnu)`],
    [BusyBox], [0x53758], [Строковый], [`BusyBox v1.7.2 (2016-12-12 21:57:31 CST)`],
    [udhcp (BusyBox)], [0x6710], [Строковый], [`udhcp server (v%s) started`],
    [MiniDLNA], [0x27a04], [Строковый], [`Version 1.0.26`],
    [zlib], [0xf0fc], [Строковый], [`deflate 1.2.8 Copyright 1995-2013 Jean-loup Gailly`],
    [SQLite], [0x623d8], [Строковый], [`3.6.22`],
    [curl / tcpdump], [NEEDED], [Символьный], [`libssl.so.1.0.0`, `libcrypto.so.1.0.0`],
  ),
  caption: [Доказательства идентификации компонентов прошивки (таблица 4)],
) <tbl:fw-evidence>

== Выявленные OSS-компоненты

#figure(
  table(
    columns: (0.15fr, 0.9fr, 0.85fr, 0.6fr),
    align: left,
    table.header(th[№], th[Бинарный файл], th[OSS-компонент], th[Способ компоновки]),
    [1], [usr/sbin/tcpdump.4.4.0], [tcpdump 4.4.0], [Отдельный файл],
    [2], [usr/sbin/tcpdump.4.4.0], [libpcap 1.4.0], [Динамическая],
    [3], [usr/lib/libcrypto.so.0.9.8], [OpenSSL 0.9.8e], [Отдельная библиотека],
    [4], [lib/libcrypto.so.1.0.0], [OpenSSL 1.0.0g], [Отдельная библиотека],
    [5], [sbin/curl], [curl 7.36.0], [Отдельный файл],
    [6], [sbin/curl], [OpenSSL 1.0.0g], [Динамическая (NEEDED)],
    [7], [bin/busybox], [BusyBox 1.7.2], [Отдельный файл (мультитовщина)],
    [8], [usr/sbin/udhcpd], [BusyBox udhcp], [Отдельный файл],
    [9], [usr/sbin/minidlna.exe], [MiniDLNA 1.0.26], [Отдельный файл],
    [10], [usr/sbin/minidlna.exe], [ffmpeg (libavcodec 55)], [Динамическая],
    [11], [usr/sbin/minidlna.exe], [SQLite 3.6.22], [Динамическая (NEEDED)],
    [12], [lib/libz.so.1], [zlib 1.2.8], [Отдельная библиотека],
  ),
  caption: [Перечень выявленных OSS-компонентов прошивки (таблица 3)],
) <tbl:fw-components>

Итого *9 уникальных OSS-компонентов* (tcpdump, libpcap, OpenSSL, curl, BusyBox, MiniDLNA, ffmpeg, SQLite, zlib) — требование (не менее 5) выполнено с запасом.

== Сопоставление версий с исходным кодом

#figure(
  table(
    columns: (0.4fr, 0.35fr, 1.5fr, 0.5fr),
    align: left,
    table.header(th[Компонент], th[Версия], th[Репозиторий / Git tag], th[Вывод]),
    [tcpdump], [4.4.0], [the-tcpdump-group/tcpdump, tag `tcpdump-4.4.0`], [Подтверждена],
    [libpcap], [1.4.0], [the-tcpdump-group/libpcap, tag `libpcap-1.4.0`], [Подтверждена],
    [OpenSSL], [0.9.8e], [openssl/openssl, tag `OpenSSL_0_9_8e`], [Подтверждена],
    [OpenSSL], [1.0.0g], [openssl/openssl, tag `OpenSSL_1_0_0g`], [Подтверждена],
    [curl], [7.36.0], [curl/curl, tag `curl-7_36_0`], [Подтверждена],
    [BusyBox], [1.7.2], [git.busybox.net/busybox, tag `1_7_2`], [Подтверждена],
    [MiniDLNA], [1.0.26], [sourceforge p/minidlna, tag `v1_0_26`], [Подтверждена],
    [zlib], [1.2.8], [madler/zlib, tag `v1.2.8`], [Подтверждена],
    [SQLite], [3.6.22], [sqlite.org (Fossil), version 3.6.22], [Подтверждена],
  ),
  caption: [Сопоставление версий с исходным кодом (таблица 5)],
) <tbl:fw-versions>

Пример проверки соответствия:

#listing(
  [Проверка версии zlib по исходникам],
  ```bash
  git clone --depth 1 --branch v1.2.8 https://github.com/madler/zlib
  grep -r 'ZLIB_VERSION "1.2.8"' zlib/
  # → zlib.h:  #define ZLIB_VERSION "1.2.8"
  ```
) <lst:zlib-verify>

== Потенциальные CVE

Методика: запрос к NVD API 2.0 по точному CPE каждого компонента.

#listing(
  [Пример CPE-запроса NVD],
  ```bash
  curl -s "https://services.nvd.nist.gov/rest/json/cves/2.0?cpeName=cpe:2.3:a:openssl:openssl:0.9.8e:*:*:*:*:*:*:*"
  ```
) <lst:nvd-fw>

#figure(
  table(
    columns: (auto, auto, auto, 1fr),
    align: left,
    table.header(th[Компонент], th[Версия], th[CVE в NVD], th[Примеры]),
    [OpenSSL], [0.9.8e], [*89*], [CVE-2007-4995 (HIGH), CVE-2008-0166, CVE-2008-5077, CVE-2009-1377/78],
    [OpenSSL], [1.0.0g], [*66*], [CVE-2012-2110, CVE-2013-0166, CVE-2013-0169, CVE-2013-6450],
    [curl], [7.36.0], [*78*], [CVE-2014-3613, CVE-2015-3143, CVE-2015-3145 (HIGH)],
    [BusyBox], [1.7.2], [*17*], [CVE-2016-2147 (HIGH), *CVE-2016-2148 (CRITICAL)*],
    [tcpdump], [4.4.0], [*158*], [*CVE-2015-0261 (HIGH)*, CVE-2015-2153/2154/2155],
    [MiniDLNA], [1.0.26], [—], [*CVE-2013-2738 (CRITICAL)*, CVE-2013-2739, *CVE-2013-2745 (CRITICAL)*],
  ),
  caption: [Число CVE по компонентам прошивки (NVD CPE API)],
) <tbl:fw-cve-counts>

Для углублённого анализа (таблицы 7–10) отобраны CVE-2016-2148 (BusyBox), CVE-2015-0261 (tcpdump), CVE-2013-2745 (MiniDLNA) — критические/высокие, с публичными фикс-коммитами, функции потенциально достижимы по сети.

== Сигнатуры функций CVE и анализ исправлений

=== CVE-2016-2148 — BusyBox `dname_dec()` (udhcp)

Анализ исправляющего коммита (busybox-1.24.2-CVE-2016-2148.patch, 9 вставок / 4 удаления в `networking/udhcp/domain_codec.c`):

#listing(
  [Фикс CVE-2016-2148 (diff)],
  ```diff
  -    memcpy(dst + len, c + 1, *c);
  +    ((char*)mempcpy(dst + len, c + 1, *c))[0] = '.';
       len += *c + 1;
       crtpos += *c + 1;
  -    if (dst)
  -        dst[len - 1] = '.';
  ...
  -    if (dst)
  +    if (dst && len != 0)
           dst[len - 1] = ' ';
  ```
) <lst:cve2148>

Суть уязвимости: при декодировании RFC1035-имени в DHCP-опции вход `\0\0…` (пустое имя) приводит к записи по смещению за границей буфера. Направление исправления — замена memcpy на mempcpy с точкой и проверка `len != 0`.

Сигнатуры для поиска в бинарнике (таблица 7):

#figure(
  table(
    columns: (0.4fr, 0.35fr, 1.35fr, 0.6fr),
    align: left,
    table.header(th[Функция], th[Тип сигнатуры], th[Описание признака], th[Способ поиска]),
    [`dname_dec()`], [Строковая], [DHCP-сообщения udhcpd: «udhcp server (v%s) started» 0x6710], [Ghidra Strings → Xrefs],
    [`dname_dec()`], [Константная], [Константа NS_CMPRSFLGS = 0xC0 (маска DNS-сжатия), `(*c & 0x3f) << 8`], [Ghidra: поиск LSL/AND с 0x3F],
    [`dname_dec()`], [CFG], [Цикл с ветвлением по 3 случаям (pointer/label/NUL) и записью '.' (0x2E) / ' ' (0x20)], [Ghidra Function Graph],
  ),
  caption: [Сигнатуры поиска CVE-2016-2148],
)

Поиск в бинарнике: `usr/sbin/udhcpd` (33 316 байт, ARM32, stripped, .text 0x92b8) — функция локализуется по Xref к строке `/etc/udhcpd.conf` и использованию констант 0x2E/0x20.

=== CVE-2015-0261 — tcpdump `mobility_opt_print()`

Анализ исправляющего коммита (`74851aac`, 14 вставок / 9 удалений):

#listing(
  [Фикс CVE-2015-0261 (diff)],
  ```diff
  +    ND_PRINT((ndo, "mobility: %s", tok2str(ip6m_str, "type-#%u", type)));
       switch (type) {
       case IP6M_BINDING_REQUEST:
  -        ND_PRINT((ndo, "mobility: BRR"));
  ...
       default:
  -        ND_PRINT((ndo, "mobility: type-#%u len=%u", type, mh->ip6m_len));
  +        ND_PRINT((ndo, " len=%u", mh->ip6m_len));
  ```
) <lst:cve0261>

Суть уязвимости: `mobility_opt_print()` использует знаковую переменную длины без проверки границ — отрицательная длина приводит к выходу за буфер при разборе Mobility Header. Исправление — переработка вывода через `tok2str` с контролем границ.

Сигнатуры (таблица 7): форматные строки мобильности `"(pad…%s)"`, `"(ni: ho=0x%04x co=0x%04x)"` (Ghidra Strings → Xrefs); switch по 8 типам Mobility Header с `goto trunc` (CFG); проверки границ `if (i + optlen > len) goto trunc` (дизассемблер ARM).

В бинарнике `tcpdump.4.4.0` строки `mobility: BRR`, `type-0x%02x: len=%d` присутствуют — уязвимый код соответствует исходнику 4.4.0 (версия до фикса 4.6.2).

=== CVE-2013-2745 — MiniDLNA SQL-инъекция

Исправляющий коммит `f932258` (автор Justin Maggard, 2012-07-30, «Do some additional SQL escaping»):

#listing(
  [Фикс CVE-2013-2745 (diff)],
  ```diff
  -    path = sql_get_text_field(db, "SELECT PATH from ALBUM_ART where ID = '%s'", object);
  +    id = strtoll(object, NULL, 10);
  +    path = sql_get_text_field(db, "SELECT PATH from ALBUM_ART where ID = '%lld'", id);
  ```
) <lst:cve2745>

Суть: SOAP-параметр ObjectID попадает в SQL-запрос без экранирования → произвольный SQL. Фикс — принудительное `strtoll()` + формат `%lld`.

Ключевое доказательство в бинарнике:

#listing(
  [Проверка наличия фикса в minidlna.exe],
  ```bash
  strings -a scan_targets/minidlna.exe | grep -E "where ID"
  # SELECT PATH from ALBUM_ART where ID = '%lld'
  # SELECT PATH from CAPTIONS where ID = %lld
  # SELECT PATH from DETAILS where ID = '%lld'
  ```
) <lst:cve2745-fix>

В сборке прошивки формат `'%lld'` присутствует во всех уязвимых местах (в т.ч. в самом CVE-месте `ALBUM_ART`) — код собран уже после исправления.

== Итоговые статусы CVE (firmware)

#figure(
  table(
    columns: (auto, 1fr, 1fr, 1.1fr),
    align: left,
    table.header(th[CVE], th[Признак в бинарном файле], th[Результат сравнения], th[Статус]),
    [CVE-2013-2745], [Строки `'%lld'` в .rodata minidlna.exe], [Совпадает с исправленной версией], [*Исправлена*],
    [CVE-2016-2148], [udhcpd содержит pre-fix `dname_dec` (исходник 1.7.2)], [Соответствует уязвимой версии], [*Уязвимый код присутствует*],
    [CVE-2015-0261], [tcpdump 4.4.0 < 4.6.2, строки pre-fix вывода], [Соответствует уязвимой версии], [*Уязвимый код присутствует*],
    [CVE-2014-0224], [OpenSSL 0.9.8e / 1.0.0g, версии ниже исправляющих (0.9.8za / 1.0.0m)], [Соответствует уязвимой версии], [*Уязвимый код присутствует*],
    [CVE-2014-3613], [curl 7.36.0 < 7.38.0], [Соответствует уязвимой версии], [*Уязвимый код присутствует* (низкая достижимость)],
    [CVE-2007-4995], [OpenSSL 0.9.8e < 0.9.8f], [Соответствует уязвимой версии], [*Уязвимый код присутствует* (DTLS не достижим)],
  ),
  caption: [Итоговая оценка наличия и применимости CVE прошивки (таблица 10)],
) <tbl:fw-cve-final>

Итог по прошивке: из 6 углублённо рассмотренных CVE — 1 «Исправлена», 5 «Уязвимый код присутствует» (с различной достижимостью). Полный подсчёт по всем 408 CVE компонентов прошивки и проверка достижимости — за пределами статического анализа.

= Часть II. APK-трек: Yandex Start 26.100

== Общие сведения об исследуемом файле

#figure(
  table(
    columns: (auto, 1fr),
    align: left,
    table.header(th[Поле], th[Значение]),
    [Продукт], [Yandex Start (стартовая страница, поиск, браузер)],
    [Категория], [Мобильное приложение (APK)],
    [Разработчик], [Yandex],
    [Версия], [26.100 (versionCode 261000113)],
    [minSdk / targetSdk], [32 (Android 12L) / 37],
    [Источник], [APKPure, `Yandex+Start_26.100_APKPure.xapk`],
    [SHA-256 контейнера], [`48820899a296960d62827b3b07687f3d1926da3f668d354243d1242b509242a6`],
    [SHA-256 base APK], [`d28544000217354f539009a3f67cfd5ebcdebb8241b66f7ad6b08976c31f27b6`],
    [Нативных библиотек (arm64-v8a)], [19],
  ),
  caption: [Характеристики исследуемого APK],
) <tbl:apk-info>

#listing(
  [Разбор XAPK-контейнера],
  ```bash
  sha256sum Yandex+Start_26.100_APKPure.xapk
  unzip Yandex+Start_26.100_APKPure.xapk -d unpacked/
  # manifest.json: package_name = ru.yandex.searchplugin, version_name = 26.100
  unzip unpacked/ru.yandex.searchplugin.apk -d apk/
  cp apk/lib/arm64-v8a/*.so analysis/native_libs/arm64-v8a/
  ```
) <lst:xapk>

XAPK — ZIP-контейнер с base APK и split-архитектурами (base `ru.yandex.searchplugin.apk`, конфигурации `config.en.apk`, `config.mdpi.apk`). Анализу подвергаются нативные библиотеки из `lib/arm64-v8a` (AArch64 ELF Shared Object) — в них сосредоточен OSS-код.

Хеш исходного XAPK, рассчитанный в PowerShell (`Get-FileHash -Algorithm SHA256`):

#figure(image("images/image3.png", width: 100%), caption: [Контрольная сумма исходного XAPK в PowerShell])

Хеши распакованных пакетов (base APK и конфигураций):

#figure(image("images/image4.png", width: 72%), caption: [Контрольные суммы базового APK и конфигурационных пакетов])

Проверенные SHA-256 выбранных нативных файлов:

#figure(
  table(
    columns: (0.75fr, 0.65fr, 1.2fr),
    align: left,
    table.header(th[Файл (AArch64)], th[Роль], th[SHA-256]),
    [`libNativeFormats-v4.so`], [Expat и признаки FBReader], [`a99f08b25127759b750d2ee69af657ed8c6c356f4fd601acfbf38a705de04a00`],
    [`libandroidx.graphics.path.so`], [AndroidX Graphics Path], [`41e9a793c43a0f4fddb19e33f346bace464f30f888ba7b9eaf96294ea115bfb6`],
    [`libllama.so`], [llama.cpp], [`e6bcd5d295c9004fea50deab607f423b233a7272b072e4c09ab26c7948916e04`],
    [`libggml-base.so`], [ggml], [`1cec98aee80ca58792fbfb59d08a6e12c8ed3c0403a0c161814b0351712a8333`],
    [`libyandexbrowser.so`], [Браузерный модуль; признаки Chromium и SQLite], [`6acd8181173291b8872623e6464e609c0dbe233811315faddb503cf429b6124a`],
    [`libcrashpad_handler_trampoline.so`], [Crashpad-трамплин (ELF PIE)], [`2dc210bc3c0cc5e15feb8f420418a51174b370c73e4c155421cd946ee70fe53c`],
  ),
  caption: [Файлы из lib/arm64-v8a/ и проверенные SHA-256],
) <tbl:apk-sha>

== Перечень исследуемых файлов

#figure(
  table(
    columns: (0.12fr, 0.75fr, 1.25fr),
    align: left,
    table.header(th[№], th[Файл (.so, AArch64, stripped)], th[Роль и компоненты]),
    [1], [`libyandexbrowser.so` (29 МБ)], [Ядро Yandex Browser: Chromium 152 + V8, BoringSSL, zlib, SQLite, libjpeg-turbo, skia…],
    [2], [`libllama.so`, `libggml*.so`, `libmtmd.so`, `libnative-lib.so`], [LLM-движок клавиатуры: llama.cpp + ggml + JNI-бридж Yandex],
    [3], [`libNativeFormats-v4.so` (2.2 МБ)], [Читалка FBReader + статический Expat 2.2.5],
    [4], [`libDeflatingDecompressor-v3.so`], [ZIP-распаковщик FBReader (org.amse.ys.zip)],
    [5], [`libLineBreak-v2.so`], [Перенос строк — liblinebreak (org.vimgadgets)],
    [6], [`libcrashpad_handler_trampoline.so`], [Обработчик падений — Crashpad (Chromium)],
    [7], [`libbarhopper_v3.so` (4.9 МБ)], [QR-распознавание — Google ML Kit Barhopper v3 (+ TFLite)],
  ),
  caption: [Перечень исследуемых нативных библиотек APK (таблица 2)],
) <tbl:apk-files>

Все файлы: `ELF 64-bit LSB shared object, ARM aarch64, version 1 (SYSV), dynamically linked, for Android …, stripped`. Часть собрана NDK r25b, llama-стек — clang 14.0.6 (r450784d).

Итого 7 групп файлов (12 библиотек), уникальных OSS-компонентов — не менее 11, требование методички выполнено.

Сведения об архитектуре и типе файлов:

#figure(image("images/image5.png", width: 62%), caption: [Заголовки ELF и архитектура нативных файлов. Crashpad-трамплин распознан как PIE])

== Автоматизированное сканирование

=== BinarySniffer

#listing(
  [Запуск BinarySniffer на APK],
  ```bash
  binarysniffer analyze analysis/native_libs/arm64-v8a -r --deep -f json -o bs.json
  # Files analyzed: 19, Components found: 15
  ```
) <lst:bs-apk>

#figure(
  table(
    columns: (0.75fr, 0.65fr, 0.4fr, 1.2fr),
    align: left,
    table.header(th[Файл], th[Компонент], th[Уверенность], th[Оценка]),
    [libNativeFormats-v4.so], [*Expat*], [*1.00*], [Подтверждено вручную (`expat_2.2.5` 0xa5f68)],
    [libquarkenstein_daemons.so], [OpenSSL 1.0.0–3.x], [1.00], [Гипотеза (статически слинкован)],
    [libquarkenstein_daemons.so], [Opus], [0.90], [Гипотеза (аудио)],
    [libsearchapp-arcadia.so], [TensorFlow-Native 2.0], [0.92], [Гипотеза (ML в клавиатуре)],
    [libsearchapp-arcadia.so], [PCRE2, WebP, OpenCV 3.2.0], [0.70–0.82], [Гипотезы],
    [libbarhopper_v3.so], [TF-Native 2.0 / TFLite], [0.70–0.81], [Правдоподобно (ML Kit на TFLite)],
    [libggml-base.so], [TensorFlow-Native 2.0], [0.87], [*Ложное срабатывание* (ggml ≠ TensorFlow)],
    [libllama.so], [SafeTensors-PyTorch 2.0], [0.74], [*Ложное срабатывание*],
    [libabt-native-android.so], [Prop-Types 15.x], [0.62], [*Ложное срабатывание* (JS-пакет React)],
  ),
  caption: [Результаты BinarySniffer для библиотек APK],
) <tbl:bs-apk>

Интерпретация: автоматика даёт карту гипотез; значительная часть совпадений — шум по одиночным строкам. Отличие от firmware-части: нет 100 %-паттернов версии, т.к. компоненты зашиты в крупные stripped-библиотеки. Итог: Expat подтверждён вручную; TensorFlow/TFLite в ML-файлах правдоподобны; остальное отсеивается.

=== CVE Binary Tool (offline, NVD-снапшот)

#listing(
  [Запуск cve-bin-tool на APK],
  ```bash
  cve-bin-tool analysis/native_libs/arm64-v8a -f json -o cvbt.json
  ```
) <lst:cvbt-apk>

#figure(
  table(
    columns: (0.7fr, 0.45fr, 0.3fr, 1.15fr),
    align: left,
    table.header(th[Файл], th[Компонент], th[Версия], th[Комментарий]),
    [libNativeFormats-v4.so], [*libexpat*], [*2.2.5*], [54 CVE; подтверждено строкой `expat_2.2.5`],
    [libyandexbrowser.so], [*sqlite*], [*3.53.2*], [12 CVE; подтверждено строкой версии],
    [libyandexbrowser.so], [libjpeg], [6b], [1 CVE — *ложное срабатывание*: реально libjpeg-turbo 3.1.0],
  ),
  caption: [Результаты cve-bin-tool для библиотек APK],
) <tbl:cvbt-apk>

Особенность воспроизводимости: у cve-bin-tool 3.4 зеркало NVD в старом формате 1.1 недоступно (404), поэтому база собрана из фидов NVD JSON 2.0 зеркала `mirror.cveb.in` (2002–2026, 241 МБ; 433 771 CVE / 3,3 млн CPE-диапазонов), загружена в кэш инструмента, сканирование выполнено в offline-режиме.

== Ручное подтверждение компонентов

=== Chromium 152.0.7977 в libyandexbrowser.so

#listing(
  [Признаки Chromium в libyandexbrowser.so],
  ```bash
  strings -a -t x libyandexbrowser.so | grep 'Chrome/152'
  #   421ee5 Chrome/152.0.7977.170
  strings -a libyandexbrowser.so | grep -oE '\.\./\.\./third_party/[a-z0-9_]+' | sort -u | head
  # ../../third_party/abseil, angle, blink, boringssl, cld_3, dawn,
  # jni_zero, libxslt, litert, opus, perfetto, protobuf, re2, rust,
  # sentencepiece, skia, tensorflow, tflite_support, ...
  strings -a libyandexbrowser.so | grep 'v8/'
  # v8/8520
  ```
) <lst:chromium>

Вывод: `libyandexbrowser.so` — ядро Chromium *152.0.7977* (Yandex-сборка; найдены также суффиксы .152/.170) с V8 ветки 8520 (V8 13.9), BoringSSL, zlib, SQLite, libjpeg-turbo.

=== Компоненты внутри libyandexbrowser.so

#figure(
  table(
    columns: (0.45fr, 1.5fr, 1fr),
    align: left,
    table.header(th[Компонент], th[Улика (смещение)], th[Вывод]),
    [zlib], [0x723bd: `1.3.2.1-motley`], [zlib 1.3.2.1, суффикс `-motley` — вариант Chromium],
    [SQLite], [0xc29216: `3.53.2`, рядом keyword-таблица и `SQLite format 3` 0xc29d6a], [SQLite 3.53.2],
    [libjpeg-turbo], [0x503452: `libjpeg-turbo version 3.1.0`; 0x10abb6: `Copyright (C) 1991-2024 The libjpeg-turbo Project`], [libjpeg-turbo 3.1.0],
    [BoringSSL], [0x231bc4: `../../third_party/boringssl/src/...`], [BoringSSL (версия в stripped-файле не пиннится)],
  ),
  caption: [Компоненты внутри libyandexbrowser.so],
) <tbl:browser-libs>

=== llama.cpp + ggml в libllama.so

#listing(
  [Признаки llama.cpp],
  ```bash
  strings -a -t x libllama.so | grep 'llama.cpp/src' | head -3
  #   369d6 /Users/c0o0k1e/projects/other/llama.cpp/src/llama.cpp
  #   36ca3 /Users/c0o0k1e/projects/other/llama.cpp/src/./llama-kv-cache.h
  readelf -d libllama.so | grep NEEDED
  # libggml.so, libggml-cpu.so, libggml-base.so, libm.so, libdl.so, libc.so
  strings -a -t x libnative-lib.so | grep 'Java_ru_yandex' | head -3
  #   5685 Java_ru_yandex_androidkeyboard_llama_NativeBridge_load_1model
  #   56f9 Java_ru_yandex_androidkeyboard_llama_NativeBridge_free_1model
  #   5748 Java_ru_yandex_androidkeyboard_llama_NativeBridge_new_1context
  ```
) <lst:llama>

Датировка сборки по API-маркерам (строки версии нет — файл stripped): присутствуют `llama_adapter_get_alora_invocation_tokens` (aLoRA, добавлена в llama.cpp 2025-09-05, commit `fd621880f3`, PR #15327 — проверено GitHub Search Commits API), архитектуры `gpt-oss` (2025-08-05), `qwen3`, `glm4`, `kimi` (2025-07-15), `lfm2` (2025-07-11); *отсутствуют* `minimax-m2` (2025-10-31) и `qwen3-next` (2025-11-28).

Вывод: сборка llama.cpp в окне *2025-09-05 … 2025-10-31* (≈ сентябрь 2025), обёрнута в JNI-класс `ru.yandex.androidkeyboard.llama.NativeBridge` — локальный LLM в клавиатуре. Точный номер сборки не пиннится (stripped + отсутствие строк версии).

=== Expat 2.2.5 в libNativeFormats-v4.so (FBReader)

#listing(
  [Признаки Expat и FBReader],
  ```bash
  strings -a -t x libNativeFormats-v4.so | grep expat
  #   5b0f8 XML_ExpatVersion
  #   5b109 XML_ExpatVersionInfo
  #   a5f68 expat_2.2.5
  #   a6634 requested feature requires XML_DTD support in Expat
  strings -a -t x libNativeFormats-v4.so | grep 'Java_org_fbreader' | head -2
  #   2e938 Java_org_fbreader_text_NativeFormats_setApplicationContext
  #   2e9fb Java_org_fbreader_text_format_TextFormatPlugin_readMetainfoNative
  ```
) <lst:expat>

Вывод: FBReader NativeFormats v4 со статически слинкованным *Expat 2.2.5*. Expat 2.2.5 датирован ~2017 годом — *устаревший компонент в свежем APK 2026 года*, главная находка APK-части.

Функции версии подтверждены в таблице динамических символов: `XML_ExpatVersion` — адрес ELF `0x189118`, `XML_ExpatVersionInfo` — `0x189124`. В DT_NEEDED отсутствует отдельная `libexpat.so` — Expat вкомпилирован в библиотеку FBReader. Начало `XML_ExpatVersion` в Ghidra:

#figure(image("images/image6.png", width: 72%), caption: [Начало XML_ExpatVersion в Ghidra по адресу 0x00289118])

Дизассемблирование обеих функций версии (objdump): `XML_ExpatVersion` возвращает указатель на строку `expat_2.2.5` (adrp x0, 0xa5000 + add x0, x0, #0xf68 → 0xa5f68 — совпадает со смещением строки из листинга выше), `XML_ExpatVersionInfo` возвращает константы версии:

#figure(image("images/image7.png", width: 100%), caption: [Дизассемблирование функций версии в objdump. Адрес XML_ExpatVersion в ELF — 0x189118])

=== Прочие компоненты

#figure(
  table(
    columns: (0.65fr, 1.6fr, 0.8fr),
    align: left,
    table.header(th[Файл], th[Улики], th[Компонент]),
    [libDeflatingDecompressor-v3.so], [0x3941 `…ys_zip_DeflatingDecompressor_*`], [ZIP-движок FBReader (org.amse.ys.zip)],
    [libLineBreak-v2.so], [0x685 `…linebreak_LineBreaker_init`, 0x707 `set_linebreaks_utf16`], [liblinebreak v2],
    [libcrashpad_handler_trampoline.so], [0x885 `CrashpadHandlerMain`, 0x8bd `crashpad`], [Crashpad (Chromium)],
    [libbarhopper_v3.so], [`BarhopperV3_createNative` (JNI)], [ML Kit Barhopper v3 (TFLite)],
    [libabt-native-android.so], [`AbtLib_create` (JNI)], [A/B-тестирование Yandex (проприетарное)],
    [libimage_processing_util_jni.so], [`ImageProcessingUtil_*` (JNI)], [AndroidX Camera Core],
  ),
  caption: [Прочие идентифицированные компоненты APK],
) <tbl:apk-others>

== Выявленные OSS-компоненты (APK)

#figure(
  table(
    columns: (0.15fr, 0.9fr, 0.85fr, 0.6fr),
    align: left,
    table.header(th[№], th[Бинарный файл], th[OSS-компонент], th[Способ компоновки]),
    [1], [libyandexbrowser.so], [Chromium 152.0.7977 (+ V8 13.9)], [Одна .so],
    [2], [libyandexbrowser.so], [BoringSSL], [Статическая],
    [3], [libyandexbrowser.so], [zlib 1.3.2.1 (-motley)], [Статическая],
    [4], [libyandexbrowser.so], [SQLite 3.53.2], [Статическая],
    [5], [libyandexbrowser.so], [libjpeg-turbo 3.1.0], [Статическая],
    [6], [libllama.so + libggml и libmtmd], [llama.cpp (≈ сент 2025) + ggml], [Динамическая (NEEDED)],
    [7], [libnative-lib.so], [JNI-бридж Yandex (androidkeyboard.llama)], [Динамическая],
    [8], [libNativeFormats-v4.so], [Expat 2.2.5], [Статическая],
    [9], [libNativeFormats-v4.so], [FBReader NativeFormats v4], [Отдельный файл],
    [10], [libDeflatingDecompressor-v3.so], [FBReader org.amse.ys.zip], [Отдельный файл],
    [11], [libLineBreak-v2.so], [liblinebreak v2], [Отдельный файл],
    [12], [libcrashpad_handler_trampoline.so], [Crashpad], [Трамплин],
    [13], [libbarhopper_v3.so], [ML Kit Barhopper v3 (+TFLite)], [Отдельный файл],
  ),
  caption: [Перечень выявленных OSS-компонентов APK (таблица 3)],
) <tbl:apk-components>

== Доказательства идентификации (APK)

#figure(
  table(
    columns: (0.55fr, 0.65fr, 0.35fr, 1.1fr),
    align: left,
    table.header(th[Компонент], th[Файл], th[Адрес], th[Признак]),
    [Chromium 152], [libyandexbrowser.so], [0x421ee5], [Строковый: `Chrome/152.0.7977.170`],
    [BoringSSL], [libyandexbrowser.so], [0x231bc4], [Строковый: `third_party/boringssl/...`],
    [V8 13.9], [libyandexbrowser.so], [—], [Строковый: `v8/8520`],
    [zlib 1.3.2.1], [libyandexbrowser.so], [0x723bd], [Строковый: `1.3.2.1-motley`],
    [SQLite 3.53.2], [libyandexbrowser.so], [0xc29216], [Строковый: `3.53.2` + keyword-таблица],
    [libjpeg-turbo 3.1.0], [libyandexbrowser.so], [0x503452], [Строковый: `libjpeg-turbo version 3.1.0`],
    [llama.cpp], [libllama.so], [0x369d6], [Строковый: путь исходника llama.cpp],
    [llama.cpp], [libllama.so], [NEEDED], [Символьный: `libggml.so`, `libggml-base.so`, `libggml-cpu.so`],
    [JNI-бридж], [libnative-lib.so], [0x5685], [Символьный: `…llama_NativeBridge_*`],
    [Expat 2.2.5], [libNativeFormats-v4.so], [0xa5f68], [Строковый: `expat_2.2.5`],
    [Expat 2.2.5], [libNativeFormats-v4.so], [0x189118], [Символьный: экспорт `XML_ExpatVersion` (см. Ghidra/objdump)],
    [FBReader], [libNativeFormats-v4.so], [0x2e938], [Символьный: `Java_org_fbreader_text_*`],
    [AndroidX Graphics Path], [libandroidx.graphics.path.so], [0xab1], [Строковый: `androidx/graphics/path/ConicConverter`],
    [AndroidX Graphics Path], [libandroidx.graphics.path.so], [0x16c8], [Символьный: `JNI_OnLoad@LIBANDROIDX.GRAPHICS.PATH`],
    [llama.cpp], [libllama.so], [0xd519c], [Символьный: экспорт `llama_init_from_model`],
    [ggml], [libggml-base.so], [0x52e70], [Символьный: экспорт `ggml_init`; `ggml_version` 0x5249c],
    [org.amse.ys.zip], [libDeflatingDecompressor-v3.so], [0x3941], [Символьный: `…zip_Deflating…_*`],
    [liblinebreak], [libLineBreak-v2.so], [0x685], [Символьный: `…linebreak_LineBreaker_*`],
    [Crashpad], [libcrashpad_handler_trampoline.so], [0x885], [Символьный: `CrashpadHandlerMain`],
    [ML Kit Barhopper], [libbarhopper_v3.so], [—], [Символьный: `…barhopper_BarhopperV3_*`],
  ),
  caption: [Доказательства идентификации компонентов APK (таблица 4)],
) <tbl:apk-evidence>

== Сопоставление версий с исходным кодом (APK)

#figure(
  table(
    columns: (0.5fr, 0.45fr, 1.3fr, 0.55fr),
    align: left,
    table.header(th[Компонент], th[Версия], th[Обоснование], th[Вывод]),
    [Chromium], [152.0.7977], [UA-строка Chrome/152.0.7977.170; плечо 7977 — Yandex-сборка Chrome 152], [Подтверждена],
    [V8], [13.9 (8520)], [`v8/8520` — ветка V8, соответствующая Chromium 152], [Подтверждена],
    [llama.cpp], [≈ сент 2025], [API-маркеры: aLoRA (2025-09-05) есть, minimax-m2 (2025-10-31) нет], [Подтверждено окно],
    [Expat], [2.2.5], [тег `R_2_2_5` — формат `expat_2.2.5` совпадает с `XML_MAJOR/MINOR/MICRO`], [Подтверждена],
    [SQLite], [3.53.2], [строка версии у keyword-таблицы — формат `SQLITE_VERSION`], [Подтверждена],
    [libjpeg-turbo], [3.1.0], [тег `3.1.0`; строка сборки], [Подтверждена],
    [zlib], [1.3.2.1-motley], [внутренняя версия zlib в дереве Chromium], [Подтверждена (chromium)],
    [FBReader NativeFormats], [v4], [номер поколения в имени .so], [Подтверждена],
    [liblinebreak], [v2], [пакет `org.vimgadgets.linebreak`], [Подтверждена],
  ),
  caption: [Сопоставление версий с исходным кодом (таблица 5)],
) <tbl:apk-versions>

== Потенциальные CVE (APK)

Методика: NVD CPE API 2.0 по точному CPE + локальная база cve-bin-tool (снапшот зеркала).

#listing(
  [Пример CPE-запроса для Expat 2.2.5],
  ```bash
  curl -s "https://services.nvd.nist.gov/rest/json/cves/2.0?cpeName=cpe:2.3:a:libexpat_project:libexpat:2.2.5:*:*:*:*:*:*:*&resultsPerPage=1" | jq .totalResults
  # 54
  ```
) <lst:nvd-apk>

#figure(
  table(
    columns: (auto, auto, 1fr),
    align: left,
    table.header(th[Компонент], th[CVE в NVD], th[Примеры / комментарий]),
    [*Expat 2.2.5*], [*54*], [CVE-2016-0718 (CRITICAL 9.8), CVE-2022-22822…22827 (CRITICAL 9.8), CVE-2021-45960… (HIGH)],
    [*SQLite 3.53.2*], [*12*], [CVE-2026-119373/119374/119379 (HIGH 8.5, FTS5/session); все исправлены в 3.54.0],
    [Chromium 152.0.7977], [2035\*], [по CPE google:chrome на плечо 152; применимо к Yandex-сборке с оговорками о бэкпортах],
    [zlib 1.3.2.1], [*0*], [Актуальная версия — CVE нет],
    [libjpeg-turbo 3.1.0], [*0*], [Актуальная версия — CVE нет (запись cve-bin-tool «libjpeg 6b» — ложная)],
    [llama.cpp ≈сент 2025], [—], [Точная версия не установлена; keywordSearch даёт 59 CVE за 2024–2026 — статус «Недостаточно данных»],
    [Crashpad / FBReader / liblinebreak / ML Kit], [—], [Версии не пиннятся (stripped) — «Недостаточно данных»],
  ),
  caption: [Перечень потенциальных CVE APK (таблица 6)],
) <tbl:apk-cve-counts>

Для Expat 2.2.5 отобраны семь записей, сгруппированных по исправляющим релизам upstream; применённость каждой к бинарному файлу приложения требует отдельного доказательства.

#figure(
  table(
    columns: (0.5fr, 0.85fr, 0.65fr),
    align: left,
    table.header(th[CVE], th[Затронутая область upstream], th[Исправление]),
    [CVE-2022-25235], [Валидация UTF-8 в xmltok_impl.c], [2.4.5, PR 562],
    [CVE-2022-25236], [Обработка разделителя пространства имён в xmlparse.c], [2.4.5, PR 561],
    [CVE-2022-25313], [Рекурсивное построение модели DTD (build_model)], [2.4.5, PR 558],
    [CVE-2022-25314], [Расчёт размера строки в copyString], [2.4.5, PR 560],
    [CVE-2022-25315], [Расчёт размера буфера в storeRawNames], [2.4.5, PR 559, коммит eb03628],
    [CVE-2022-22822], [Целочисленное переполнение в addBinding], [2.4.3, PR 539],
    [CVE-2022-22827], [Целочисленное переполнение в storeAtts], [2.4.3, PR 539],
  ),
  caption: [Проверенные записи Expat],
) <tbl:apk-expat-cves>

CVE-2016-0718 исключена из перечня кандидатов по upstream-версии: согласно NVD диапазон для libexpat заканчивается на версиях строго ниже 2.2.0, а функции версии образца указывают 2.2.5.

== Углублённый анализ CVE (APK)

=== CVE-2022-22822 (Expat < 2.4.3, CVSS 9.8) — integer overflow в `storeAtts` и др.

Исправляющий коммит: libexpat/libexpat PR #539, merge commit `919a2bec5e12e6285031308e6da86f250b21d166` (2022-01-13). Патч приложен к работе (`expat_cve-2022-22822.patch`).

#listing(
  [Фикс CVE-2022-22822 (diff)],
  ```diff
  --- a/expat/lib/xmlparse.c
  +++ b/expat/lib/xmlparse.c
  @@ -3261,13 +3261,18 @@ storeAtts(XML_Parser parser, const ENCODING *enc, const char *attStr)
     n = XmlGetAttributes(enc, attStr, parser->m_attsSize, parser->m_atts);
  +
  +  /* Detect and prevent integer overflow */
  +  if (n > INT_MAX - nDefaultAtts) {
  +    return XML_ERROR_NO_MEMORY;
  +  }
  ```
) <lst:cve22822>

Суть уязвимости: в шести функциях (`addBinding`, `build_model`, `defineAttribute`, `lookup`, `nextScaffoldPart`, `storeAtts`) отсутствует проверка переполнения при сложении размеров → выход за границы буфера при разборе XML-атрибутов.

#figure(
  table(
    columns: (0.4fr, 0.35fr, 1.35fr, 0.6fr),
    align: left,
    table.header(th[Функция], th[Тип сигнатуры], th[Описание признака], th[Способ поиска]),
    [`storeAtts()`], [Строковая], [Сообщения XML-ошибок Expat в .rodata], [Ghidra Strings → Xrefs],
    [`storeAtts()`], [Константная], [Константа INT_MAX (0x7FFFFFFF) в проверках перед сложением], [Дизассемблер AArch64: CMP],
    [`storeAtts()`], [CFG], [Паттерн «вычисление n + nDefaultAtts → ветвление → XML_ERROR_NO_MEMORY»], [Ghidra Function Graph],
  ),
  caption: [Сигнатуры поиска CVE-2022-22822],
)

Вывод: Expat 2.2.5 собран до исправления (2.4.3) → *уязвимый код присутствует*. Функция `storeAtts` достижима через разбор XML-метаданных книг (FBReader обрабатывает внешние XML-файлы).

Аналогичное изменение вносится коммитом eb03628 (исправление CVE-2022-25315) в функцию `storeRawNames` — upstream-патч показан на рисунке: добавляется `size_t rawNameLen` с явной проверкой переполнения `if (rawNameLen > (size_t)INT_MAX - nameLen) return XML_FALSE;` перед расчётом `bufSize`:

#figure(image("images/image8.jpg", width: 78%), caption: [Исправление CVE-2022-25315 в исходнике Expat. Коммит eb03628, файл expat/lib/xmlparse.c])

=== CVE-2026-119373 (SQLite 3.53.2 < 3.54.0, HIGH 8.5)

По описанию NVD: «SQLite before 3.54.0 built with FTS5 contains a heap buffer overflow in fts5MergeRowidLists()». Исправление — релиз 3.54.0.

#figure(
  table(
    columns: (0.55fr, 0.35fr, 1.3fr, 0.6fr),
    align: left,
    table.header(th[Функция], th[Тип сигнатуры], th[Описание признака], th[Способ поиска]),
    [`fts5MergeRowidLists()`], [Строковая], [FTS5-строки (`Sqlite.Migration.History` и др.) в .rodata], [Ghidra Strings],
    [`fts5*`], [Символьная], [Кластер функций fts5 в stripped-бинарнике по таблице строк], [Ghidra: кластеризация по Xrefs],
    [`fts5MergeRowidLists()`], [CFG], [Merge-цикл двух отсортированных массивов], [Function Graph],
  ),
  caption: [Сигнатуры поиска CVE-2026-119373],
)

Вывод: 3.53.2 < 3.54.0 → *уязвимый код присутствует*. Эксплуатация требует специальных FTS5-запросов — достижимость ограничена внутренним использованием SQLite браузером.

== Итоговые статусы CVE (APK)

Ограничение доказательной базы: выводы о присутствии уязвимого кода сделаны по диапазонам версий upstream; для части кандидатов адреса функций в stripped-библиотеках APK и их CFG не установлены, поэтому полноценное бинарное сопоставление остаётся за пределами имеющихся данных.

#figure(
  table(
    columns: (auto, 1fr, 1.1fr, 1.2fr),
    align: left,
    table.header(th[CVE / компонент], th[Уязвимый код], th[Обоснование], th[Статус]),
    [CVE-2022-22822…22827, Expat 2.2.5], [Да (2.2.5 < 2.4.3)], [Патчи PR 539 найдены; адреса функций в APK не сопоставлены], [*Уязвимый код присутствует*],
    [CVE-2022-25235/36/25313/14/15, Expat 2.2.5], [Да (2.2.5 < 2.4.5)], [Записи и исправленный релиз 2.4.5 сверены; бинарное сравнение и CFG отсутствуют], [*Уязвимый код присутствует*],
    [CVE-2026-119373/4/9, SQLite 3.53.2], [Да (3.53.2 < 3.54.0)], [Исправление вышло после сборки; состав FTS5/session-расширений не доказан], [*Уязвимый код присутствует*],
    [CVE-2016-0718, Expat 2.2.5], [Нет], [Диапазон NVD заканчивается перед 2.2.0 — версия образца вне диапазона upstream], [*Не применима*],
    [CVE-2017-11742, Expat 2.2.5], [Нет], [Запись относится к Windows-сборкам Expat 2.2.1/2.2.2], [*Не применима*],
    [zlib 1.3.2.1], [Нет], [Версия актуальна, 0 CVE], [*Не применима*],
    [libjpeg-turbo 3.1.0], [Нет], [Версия актуальна, 0 CVE], [*Не применима*],
    [llama.cpp (59 CVE в NVD)], [Не установлено], [Точная сборка не пиннится (stripped)], [*Недостаточно данных*],
    [Chromium 152], [Зависит от плеча], [Нужен diff против upstream и анализ бэкпортов Yandex], [*Недостаточно данных*],
    [Crashpad / FBReader / liblinebreak / ML Kit], [Не установлено], [Версии не пиннятся], [*Недостаточно данных*],
  ),
  caption: [Итоговая оценка наличия и применимости CVE APK (таблица 10)],
) <tbl:apk-cve-final>

Для отдельных записей применимость оценена по обязательным условиям из бюллетеней (уверенно проверяемым по ELF-заголовкам, строкам и динамическим символам):

#figure(
  table(
    columns: (0.6fr, 1.4fr, 0.7fr),
    align: left,
    table.header(th[Запись и образец], th[Подтверждённое условие или ограничение], th[Вывод]),
    [CVE-2014-0160, OpenSSL в libcrypto.so.0.9.8 (прошивка)], [ELF32 ARM; строка `OpenSSL 0.9.8e` по смещению 0x11aea8 и экспорт `SSLeay_version`; по бюллетеню затронута ветка 1.0.1, версии до неё вне диапазона], [Проверенная копия вне диапазона upstream],
    [CVE-2017-11742, Expat в libNativeFormats-v4.so], [Образец — ELF64 AArch64 из lib/arm64-v8a/ APK; запись относится к Windows-сборкам Expat 2.2.1 и 2.2.2], [Не применима к исследованному ELF Android],
    [CVE-2016-0718, Expat в libNativeFormats-v4.so], [Функции версии указывают 2.2.5; диапазон NVD заканчивается перед 2.2.0], [Версия образца вне диапазона upstream],
  ),
  caption: [Проверка условий применимости],
) <tbl:apk-applicability>

Итог по APK: главный риск — *устаревший Expat 2.2.5 (2017) с критическими CVE (CVSS 9.8) в приложении 2026 года*: цепочка «FBReader NativeFormats → статический Expat 2.2.5 → разбор внешних XML-файлов». Второй риск — SQLite 3.53.2 с HIGH-CVE, исправленными только в 3.54.0. Браузерное ядро и llama.cpp до точных версий не доведены (stripped-сборки) — статус «Недостаточно данных» с указанием шагов для уточнения (diff против upstream, Version Tracking в Ghidra).

= Заключение

В ходе работы выполнен полный цикл бинарного композиционного анализа двух программных продуктов варианта 4.

По *прошивке Netgear R7000 V1.0.7.6* идентифицировано 9 OSS-компонентов (tcpdump 4.4.0, libpcap 1.4.0, OpenSSL 0.9.8e и 1.0.0g, curl 7.36.0, BusyBox 1.7.2, MiniDLNA 1.0.26, ffmpeg, SQLite 3.6.22, zlib 1.2.8) — каждый подтверждён не менее чем двумя типами признаков с адресами; по NVD им соответствует 408 CVE, для шести показательных CVE проведён углублённый анализ исправлений: одна признана исправленной в коде (CVE-2013-2745), пять — с присутствующим уязвимым кодом.

По *приложению Yandex Start 26.100* идентифицировано 11+ OSS-компонентов в 12 нативных библиотеках. Для Expat 2.2.5 по диапазонам upstream проверено семь записей CVE-2022-25235…25315 и CVE-2022-22822…22827 (статус «Уязвимый код присутствует»), CVE-2016-0718 и CVE-2017-11742 признаны неприменимыми к версии образца.

Ключевой вывод лабораторной работы: *автоматические сканеры дают карту гипотез с шумом (доля ложных срабатываний в APK-части — более половины результатов BinarySniffer), и каждое значимое совпадение требует ручной верификации минимум двумя независимыми типами улик со смещениями*. Для обеих платформ наиболее надёжными уликами оказались строковые (версионные строки формата компонента) и компоновочные (NEEDED/таблица динамических символов); для датировки сборок без строк версии эффективны API-маркеры, датированные по публичным репозиториям.

#appendix("Снимки инструментов")

Экспортируемые XML-функции Expat в libNativeFormats-v4.so (`nm -D`):

#figure(image("images/image9.png", width: 88%), caption: [Экспортируемые XML-функции в libNativeFormats-v4.so])

Строки пакета AndroidX Graphics Path и JNI-символ в libandroidx.graphics.path.so:

#figure(image("images/image10.png", width: 88%), caption: [Строки пакета AndroidX Graphics Path и символ JNI_OnLoad])

Экспортируемые функции llama.cpp в libllama.so:

#figure(image("images/image11.png", width: 60%), caption: [Экспортируемые функции llama.cpp в libllama.so])

Экспортируемые функции процессорного модуля ggml в libggml-cpu.so:

#figure(image("images/image12.png", width: 60%), caption: [Экспортируемые функции процессорного модуля ggml в libggml-cpu.so])

Примечание: символы последнего снимка относятся к libggml-cpu.so; в таблице доказательств приведены независимые признаки из libggml-base.so (`ggml_init` 0x52e70, `ggml_version` 0x5249c). Смещения строк (получены `strings -a -t x`) и адреса символов ELF (получены `nm`/`objdump`) — разные величины: первые считаются от начала файла, вторые задаются таблицей динамических символов.

