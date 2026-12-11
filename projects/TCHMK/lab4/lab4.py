# -*- coding: utf-8 -*-
"""
Лабораторная работа 4. Дискретное логарифмирование в конечном поле.

Элемент a имеет порядок q по модулю p. Найти дискретный логарифм x
(1 < x < q): a^x = b (mod p) тремя методами:
  1) ро-методом Полларда;
  2) методом Гельфонда (baby-step giant-step);
  3) методом базы разложения (индексным методом).

Исходные данные по умолчанию - пример из учебника:
Маховенко Е. Б. Теоретико-числовые методы в криптографии. М.: Гелиос АРВ,
2006, лабораторная работа 4, с. 299-303.

Данные варианта (файл 2026_kvar6.txt, задание 4) передаются аргументами
командной строки, например:
    python lab4.py --a 3 --b 7 \\
        --p 566911787706883055639 --q 283455893853441527819

При большом q ро-метод ограничивается числом итераций --rho-max-iters,
метод Гельфонда прерывается с диагностикой, если объём базы данных
s = [sqrt(q)] + 1 превышает --gelfond-max-entries; метод базы разложения
работает с расширенной базой из простых чисел до --index-limit.
"""
import argparse
import json
import random
import time
from collections import deque
from math import gcd, isqrt

BRUTE_LIMIT = 10 ** 6        # порядок, при котором допустим контрольный перебор
TRACE_LIMIT = 10000          # до какой итерации хранится полная трасса ро-метода


def factorize(n):
    """Разложение числа n на простые множители (пробными делениями)."""
    f = []
    d = 2
    while d * d <= n:
        while n % d == 0:
            f.append(d)
            n //= d
        d += 1
    if n > 1:
        f.append(n)
    return f


def canonical(n):
    """Каноническая запись разложения n (для вывода на экран)."""
    cnt = {}
    for d in factorize(n):
        cnt[d] = cnt.get(d, 0) + 1
    return " * ".join(str(d) if c == 1 else f"{d}^{c}"
                      for d, c in sorted(cnt.items()))


def is_prime(n):
    """Проверка простоты (вероятностный тест Миллера-Рабина)."""
    if n < 2:
        return False
    for pr in (2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37):
        if n % pr == 0:
            return n == pr
    d, r = n - 1, 0
    while d % 2 == 0:
        d //= 2
        r += 1
    for w in (2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37):
        x = pow(w, d, n)
        if x in (1, n - 1):
            continue
        for _ in range(r - 1):
            x = x * x % n
            if x == n - 1:
                break
        else:
            return False
    return True


def all_divisors(n):
    """Все делители числа n в возрастающем порядке."""
    fs = factorize(n)
    divs = {1}
    for f in fs:
        divs |= {d * f for d in divs}
    return sorted(divs)


def xgcd(a, b):
    """Расширенный алгоритм Евклида: (g, x, y), g = a*x + b*y."""
    if b == 0:
        return a, 1, 0
    g, x1, y1 = xgcd(b, a % b)
    return g, y1, x1 - (a // b) * y1


def inv_mod(e, m):
    """Обратный элемент к e по модулю m (расширенный алгоритм Евклида)."""
    g, x, _ = xgcd(e % m, m)
    if g != 1:
        raise ValueError("обратного элемента не существует")
    return x % m


def solve_linear_congruence(A, B, M):
    """Решение сравнения A*x = B (mod M): список решений по модулю M."""
    A, B, M = A % M, B % M, M
    g = gcd(gcd(A, M), B)
    A, B, M = A // g, B // g, M // g
    if gcd(A, M) != 1:
        return []          # решений нет
    x0 = (B * inv_mod(A, M)) % M
    return [x0 + i * M for i in range(g)]


# ================================================================ 1. Проверка данных
def check_data(p, a, b, q):
    """Проверка исходных данных; при малом q - контрольный перебор."""
    print("=" * 78)
    print("ПРОВЕРКА ИСХОДНЫХ ДАННЫХ")
    print("=" * 78)
    print(f"p = {p}, a = {a}, b = {b}")
    print(f"p простое: {is_prime(p)}")
    if p - 1 == 2 * q and is_prime(q):
        print(f"p - 1 = 2 * q = 2 * {q} (p = 2q + 1, оба простые)")
    else:
        print(f"p - 1 = {factorize(p - 1)} (каноническое: {canonical(p - 1)})")
    if q <= 10 ** 12:
        ord_divs = all_divisors(q)
        ok = all(pow(a, d, p) != 1 for d in ord_divs[:-1]) and pow(a, q, p) == 1
    else:                  # q простое и велико: достаточно a^q = 1, a != 1
        ok = pow(a, q, p) == 1 and a % p != 1
    print(f"порядок a по модулю p: q = {q} (проверено по всем делителям q: {ok})")
    print(f"q простое: {is_prime(q)}")
    print(f"b принадлежит <a> (b^q = 1 mod p): {pow(b, q, p) == 1}")
    if q <= BRUTE_LIMIT:   # контрольный логарифм прямым перебором
        x_ctrl = None
        cur = 1
        for i in range(1, q):
            cur = cur * a % p
            if cur == b:
                x_ctrl = i
                break
        print(f"контрольное значение (прямым перебором): x = {x_ctrl}")
        print(f"проверка: {a}^{x_ctrl} mod {p} = {pow(a, x_ctrl, p)} = b")
    else:
        x_ctrl = None
        print(f"прямой перебор не выполняется: q = {q} > {BRUTE_LIMIT};")
        print("контроль - прямая проверка a^x = b (mod p) по найденному x")
    return x_ctrl


# ================================================================ 2. ро-метод Полларда
def pollard_rho(p, a, b, q, threshold, max_iters=2 * 10 ** 6, verbose=True):
    """Дискретное логарифмирование ро-методом Полларда (алгоритм 7.1).

    "Ветвящееся" отображение (как в примере отчёта учебника, с. 301):
        f(u) = u*a (mod p)  при u < threshold,
        f(u) = u*b (mod p)  при u >= threshold.
    Логарифм значения отслеживается как alpha + beta*x (mod q).
    Последовательности: c (черепаха, шаг f) и d (заяц, шаг f(f)).
    Если коллизия не найдена за max_iters итераций, метод останавливается.
    """
    init_variants = [(2, 0)]        # начальные значения (u, v): c0 = a^u * b^v
    attempts = []

    for (u0, v0) in init_variants:
        c_val = pow(a, u0, p) * pow(b, v0, p) % p
        c_al, c_be = u0 % q, v0 % q              # log_a(c) = c_al + c_be*x
        d_val, d_al, d_be = c_val, c_al, c_be
        t0 = time.perf_counter()
        trace = [(0, c_val, c_al, c_be, d_val, d_al, d_be)]
        rolling = deque(maxlen=5)               # последние итерации (если много)
        i = 0
        collided = False
        while i < max_iters:
            if c_val < threshold:                # шаг черепахи: c <- f(c)
                c_val = c_val * a % p
                c_al = (c_al + 1) % q
            else:
                c_val = c_val * b % p
                c_be = (c_be + 1) % q
            for _ in range(2):                   # шаг зайца: d <- f(f(d))
                if d_val < threshold:
                    d_val = d_val * a % p
                    d_al = (d_al + 1) % q
                else:
                    d_val = d_val * b % p
                    d_be = (d_be + 1) % q
            i += 1
            row = (i, c_val, c_al, c_be, d_val, d_al, d_be)
            if i <= TRACE_LIMIT:
                trace.append(row)
            else:
                rolling.append(row)
            if i % 250000 == 0 and verbose:
                print(f"  итерация {i}: c = {c_val}, d = {d_val} "
                      f"(прошло {time.perf_counter() - t0:.1f} с)")
            if c_val == d_val:
                collided = True
                break
        elapsed = time.perf_counter() - t0
        if not collided:                         # коллизия не найдена - диагноз
            return {"x": None, "u0": u0, "v0": v0, "iterations": i,
                    "elapsed": elapsed, "threshold": threshold,
                    "trace_head": trace[:5], "trace_tail": list(rolling),
                    "collided": False}
        A = (c_be - d_be) % q                    # A*x = B (mod q)
        B = (d_al - c_al) % q
        sols = solve_linear_congruence(A, B, q)
        attempts.append((u0, v0, i, A, B, sols, elapsed, trace))
        if sols and any(1 < s < q and pow(a, s, p) == b for s in sols):
            break
        init_variants.append((u0 + 7, v0 + 5))   # вырожденность - смена старта

    u0, v0, i, A, B, sols, elapsed, trace = attempts[-1]
    x = next(s for s in sols if 1 < s < q and pow(a, s, p) == b)

    # среднее время на 1000 запусков (только цикл поиска коллизии)
    avg_time = None
    if i <= 200:
        t1 = time.perf_counter()
        for _ in range(1000):
            cc = pow(a, u0, p) * pow(b, v0, p) % p
            dd = cc
            while True:
                if cc < threshold:
                    cc = cc * a % p
                else:
                    cc = cc * b % p
                for _ in range(2):
                    if dd < threshold:
                        dd = dd * a % p
                    else:
                        dd = dd * b % p
                if cc == dd:
                    break
        avg_time = (time.perf_counter() - t1) / 1000

    if verbose:
        print("=" * 78)
        print("РО-МЕТОД ПОЛЛАРДА")
        print("=" * 78)
        print(f"отображение: f(u) = u*{a} (mod p) при u < {threshold}; "
              f"f(u) = u*{b} (mod p) при u >= {threshold}")
        print(f"начальное значение: c0 = d0 = a^{u0} * b^{v0} (mod p) = "
              f"{pow(a, u0, p) * pow(b, v0, p) % p};  log_a(c0) = {u0} + {v0}x")
        if len(attempts) == 1:
            print(f"смен начального значения: {len(attempts) - 1} (не потребовалось)")
        else:
            print(f"смен начального значения: {len(attempts) - 1}")
        print()
        print("Итерации (первые 5):   i | c        log_a(c) | d        log_a(d)")
        for r in trace[:5]:
            print(f"                      {r[0]:2d} | {r[1]:6d}   {r[2]:2d}+{r[3]:2d}x "
                  f"| {r[4]:6d}   {r[5]:2d}+{r[6]:2d}x")
        print("Итерации (последние 5):")
        for r in trace[-5:]:
            print(f"                      {r[0]:2d} | {r[1]:6d}   {r[2]:2d}+{r[3]:2d}x "
                  f"| {r[4]:6d}   {r[5]:2d}+{r[6]:2d}x")
        print()
        (ic, cc, ac, bc, dc_, adc, bdc) = trace[-1]
        A_red = A if A <= q // 2 else A - q       # симметричный представитель
        print(f"коллизия на итерации i = {ic}:  c = d = {cc}")
        print(f"уравнение:  {ac} + {bc}x = {adc} + {bdc}x (mod {q})")
        print(f"          => {A_red}*x = {B} (mod {q}),  т.е. x = {B}*({A_red})^(-1) (mod {q})")
        print(f"решение сравнения (расширенный алгоритм Евклида): x = {x}")
        print(f"число итераций: {ic} (вычислений f: {ic * 3})")
        if avg_time is not None:
            print(f"время работы: {elapsed * 1000:.3f} мс (однократный запуск), "
                  f"{avg_time * 1000:.3f} мс (среднее по 1000 запускам)")
        print(f"проверка: {a}^{x} mod {p} = {pow(a, x, p)} = b "
              f"({'ок' if pow(a, x, p) == b else 'ОШИБКА'})")
    return {"x": x, "threshold": threshold, "u0": u0, "v0": v0,
            "iterations": i, "trace": trace, "elapsed": elapsed,
            "avg_time": avg_time, "A": A, "B": B, "restarts": len(attempts) - 1,
            "collided": True}


def report_rho_no_collision(res, p, a, b, q, verbose=True):
    """Диагностика ро-метода, если коллизия не найдена за лимит итераций."""
    import math
    i, elapsed = res["iterations"], res["elapsed"]
    speed = i / elapsed
    expected = math.sqrt(math.pi * q / 2)         # парадокс дней рождения
    if verbose:
        print("=" * 78)
        print("РО-МЕТОД ПОЛЛАРДА")
        print("=" * 78)
        print(f"отображение: f(u) = u*{a} (mod p) при u < {res['threshold']}; "
              f"f(u) = u*{b} (mod p) при u >= {res['threshold']}")
        print(f"начальное значение: c0 = d0 = a^{res['u0']} * b^{res['v0']} "
              f"(mod p) = {pow(a, res['u0'], p) * pow(b, res['v0'], p) % p}")
        print(f"выполнено {i} итераций ({i * 3} вычислений f) за "
              f"{elapsed:.1f} с; коллизия не найдена")
        print(f"скорость: ~{speed:,.0f} итераций/с "
              f"({elapsed / i * 1e6:.2f} мкс на итерацию)")
        print(f"ожидаемое число итераций до коллизии sqrt(pi*q/2) = "
              f"{expected:.3e}")
        print(f"доля выполненного: {i / expected:.2e} ({i / expected * 100:.4f}%)")
        print(f"оценка времени до коллизии при этой скорости: "
              f"~{expected / speed / 3600:.0f} ч "
              f"({expected / speed / 86400:.1f} сут)")
        print("вывод: алгоритм работает корректно, но при данном q практически")
        print("нереализуем: сложность O(sqrt(q)) при q порядка 10^20")
    res["expected_iters"] = expected
    res["speed"] = speed
    return res


# ================================================================ 3. метод Гельфонда
def gelfond(p, a, b, q, max_entries=10 ** 7, verbose=True):
    """Дискретное логарифмирование методом Гельфонда (теорема 7.1).

    s = [sqrt(q)] + 1. База данных { b*a^(-k*s) (mod p), k }, k = 0..s-1,
    сортируется по первой координате (вычету). Затем строится
    последовательность a^t (mod p), t = 0, 1, ..., до совпадения
    с элементом базы данных. При s > max_entries метод прерывается
    с диагностикой (память O(sqrt(q)) недопустимо велика).
    """
    s = isqrt(q - 1) + 1              # s = [sqrt(q)] + 1,  s^2 >= q
    if s > max_entries:
        mem_bytes = s * 70             # словарь Python: ~70 байт на запись
        if verbose:
            print("=" * 78)
            print("МЕТОД ГЕЛЬФОНДА")
            print("=" * 78)
            print(f"s = [sqrt(q)] + 1 = {isqrt(q - 1)} + 1 = {s},  s^2 >= q = {q}")
            print(f"требуемый объём базы данных: {s} записей "
                  f"(~{mem_bytes / 10 ** 12:.1f} ТБ памяти)")
            print(f"превышен лимит {max_entries} записей - метод пропущен;")
            print("сложность O(sqrt(q)) по времени и памяти при q порядка 10^20")
            print("исключает практическое применение (нужна память порядка ТБ)")
        return {"x": None, "s": s, "skipped": True,
                "mem_bytes": mem_bytes, "max_entries": max_entries}

    t0 = time.perf_counter()
    a_inv = inv_mod(a, p)
    a_inv_s = pow(a_inv, s, p)        # a^(-s) (mod p)
    db = []                           # база данных
    w = b % p
    for k in range(s):
        db.append((w, k))
        w = w * a_inv_s % p
    db_sorted = sorted(db)            # сортировка по первой координате
    db_map = {val: k for val, k in db}
    t = 0                             # последовательность a^t
    val = 1
    seq = [1]
    while val not in db_map:
        val = val * a % p
        t += 1
        seq.append(val)
    k = db_map[val]
    x = (t + k * s) % q
    elapsed = time.perf_counter() - t0

    # среднее время на 1000 запусков (только для малых размеров базы)
    if s <= 5000:
        t1 = time.perf_counter()
        for _ in range(1000):
            w = b % p
            for k2 in range(s):
                w = w * a_inv_s % p
            v2 = 1
            for _ in range(t):
                v2 = v2 * a % p
        avg_time = (time.perf_counter() - t1) / 1000
    else:
        avg_time = elapsed

    if verbose:
        print("=" * 78)
        print("МЕТОД ГЕЛЬФОНДА")
        print("=" * 78)
        print(f"s = [sqrt({q})] + 1 = {isqrt(q - 1)} + 1 = {s},  s^2 = {s * s} >= q = {q}")
        print(f"a^(-1) = {a_inv} (mod {p});  a^(-s) = a^(-{s}) = {a_inv_s} (mod {p})")
        print(f"объём базы данных: {len(db_sorted)} элементов (k = 0..{s - 1})")
        print()
        print("База данных { b*a^(-k*s) (mod p), k }, отсортированная по первой")
        print("координате. Первые 5 элементов:")
        for vv, kk in db_sorted[:5]:
            print(f"    {{ {vv}, {kk} }}")
        print("Последние 5 элементов:")
        for vv, kk in db_sorted[-5:]:
            print(f"    {{ {vv}, {kk} }}")
        print()
        print(f"последовательность a^t (mod p), t = 0, 1, ...: 1, {a}, "
              f"{a * a % p}, ... - найдено совпадение при t = {t}")
        print(f"a^{t} = {val} = b*a^(-{k}*{s}) (mod p)  (элемент базы с k = {k})")
        print(f"уравнение:  x = t + k*s (mod {q}) = {t} + {k}*{s} = {t + k * s} (mod {q})")
        print(f"метод решения: прямое вычисление (сравнение имеет единственное")
        print(f"решение по модулю q, так как оно задаёт x однозначно)")
        print(f"ответ: x = {x}")
        print(f"время работы: {elapsed * 1000:.3f} мс (однократный запуск), "
              f"{avg_time * 1000:.3f} мс (среднее по 1000 запускам)")
        print(f"проверка: {a}^{x} mod {p} = {pow(a, x, p)} = b "
              f"({'ок' if pow(a, x, p) == b else 'ОШИБКА'})")
    return {"x": x, "s": s, "db_sorted": db_sorted, "t": t, "k": k,
            "a_inv": a_inv, "a_inv_s": a_inv_s, "elapsed": elapsed,
            "avg_time": avg_time, "seq_head": seq[:9], "skipped": False}


# ================================================================ 4а. метод базы
#                                                  разложения (малое q, учебный пример)
def format_vec(vec, B):
    """Строковое представление разложения по базе B."""
    parts = []
    if vec[0]:
        parts.append("-1")
    for j, pr in enumerate(B):
        if pr == -1:
            continue
        if vec[j] == 1:
            parts.append(str(pr))
        elif vec[j] > 1:
            parts.append(f"{pr}^{vec[j]}")
    return "*".join(parts) if parts else "1"


def index_calculus_small(p, a, b, q, verbose=True, max_u=100000):
    """Дискретное логарифмирование методом базы разложения (алгоритм 7.3).

    B = {-1, 2, 3, ..., 43}. Последовательно (u = 1, 2, ...) ищутся B-гладкие
    значения a^u (mod p); гладким может быть и p - a^u (в разложении
    участвует -1). Составляется система линейных сравнений
    u_i = e_i0*y_0 + sum e_ij*y_j (mod q); сбор прекращается, когда ранг
    системы становится равным числу активных неизвестных. Не встретившиеся
    элементы базы отбрасываются (изменённая база B'). Затем гауссовым
    исключением по модулю q находятся y_j, подбирается v с B'-гладким
    b^v и решается сравнение v*x = sum f_j*y_j (mod q).
    """
    t0 = time.perf_counter()
    B = [-1, 2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43]
    m = len(B)

    def smooth_vec(n, base):
        """Вектор показателей разложения |n| по базе base или None.
        B-гладким может быть как n, так и p - n (тогда есть множитель -1)."""
        vec = [0] * len(base)
        num = n
        for j, pr in enumerate(base):
            if pr == -1:
                continue
            while num % pr == 0:
                num //= pr
                vec[j] += 1
        if num == 1:
            return vec
        vec = [0] * len(base)
        num = p - n
        for j, pr in enumerate(base):
            if pr == -1:
                continue
            while num % pr == 0:
                num //= pr
                vec[j] += 1
        if num == 1:
            vec[0] = 1               # множитель -1
            return vec
        return None

    def matrix_rank(M, q):
        """Ранг матрицы M по модулю q (гауссово исключение)."""
        M = [row[:] for row in M]
        n = len(M)
        mm = len(M[0]) if n else 0
        rank = 0
        for col in range(mm):
            piv = next((r for r in range(rank, n) if M[r][col] % q != 0), None)
            if piv is None:
                continue
            M[rank], M[piv] = M[piv], M[rank]
            inv_p = inv_mod(M[rank][col], q)
            M[rank] = [(v * inv_p) % q for v in M[rank]]
            for r in range(n):
                if r != rank and M[r][col] % q != 0:
                    factor = M[r][col]
                    M[r] = [(M[r][j] - factor * M[rank][j]) % q for j in range(mm)]
            rank += 1
            if rank == n:
                break
        return rank

    def gauss_solve(M, rhs, q):
        """Гауссово исключение по модулю q: единственное решение либо None."""
        n, mm = len(M), len(M[0])
        M = [row[:] + [rhs[i] % q] for i, row in enumerate(M)]
        piv_cols = []
        rank = 0
        for col in range(mm):
            piv = next((r for r in range(rank, n) if M[r][col] % q != 0), None)
            if piv is None:
                continue
            M[rank], M[piv] = M[piv], M[rank]
            inv_p = inv_mod(M[rank][col], q)
            M[rank] = [(v * inv_p) % q for v in M[rank]]
            for r in range(n):
                if r != rank and M[r][col] % q != 0:
                    factor = M[r][col]
                    M[r] = [(M[r][j] - factor * M[rank][j]) % q
                            for j in range(mm + 1)]
            piv_cols.append(col)
            rank += 1
            if rank == n:
                break
        for r in range(rank, n):     # проверка совместности
            if all(M[r][c] % q == 0 for c in range(mm)) and M[r][mm] % q != 0:
                return None
        if rank < mm:                 # система недоопределена
            return None
        sol = [0] * mm
        for r, c in enumerate(piv_cols):
            sol[c] = M[r][mm] % q
        return sol

    # --- 1. сбор B-гладких степеней a^u, u = 1, 2, ...
    relations = []                   # (u, a^u mod p, вектор по полной базе)
    u = 0
    while u < max_u:
        u += 1
        val = pow(a, u, p)
        vec = smooth_vec(val, B)
        if vec is None:
            continue
        relations.append((u, val, vec))
        used = {j for (uu, vv, vec2) in relations for j in range(m) if vec2[j]}
        active = sorted(used)
        E = [[vec2[j] for j in active] for (uu, vv, vec2) in relations]
        if matrix_rank(E, q) == len(active) and len(relations) >= len(active) + 2:
            break

    active = sorted({j for (uu, vv, vec2) in relations
                     for j in range(m) if vec2[j]})
    B_active = [B[j] for j in active]
    unused = [B[j] for j in range(m) if j not in active]
    u_max = relations[-1][0]
    n_trials = u_max                 # испытано показателей u = 1..u_max

    # --- 2. система линейных сравнений u_i = sum e_ij*y_j (mod q)
    Msys = [[vec2[j] for j in active] for (uu, vv, vec2) in relations]
    rhs = [uu % q for (uu, vv, vec2) in relations]
    y = gauss_solve(Msys, rhs, q)    # гауссово исключение по модулю q

    # --- 3. подбор v: b^v (mod p) B'-гладко (проверяется и p - b^v)
    v = 0
    while True:
        v += 1
        val_b = pow(b, v, p)
        vec_b = smooth_vec(val_b, B_active)
        if vec_b is not None:
            break
    C = sum(vec_b[j] * y[j] for j in range(len(active))) % q
    sols = solve_linear_congruence(v, C, q)
    x = next(s for s in sols if 1 < s < q and pow(a, s, p) == b)
    elapsed = time.perf_counter() - t0

    if verbose:
        print("=" * 78)
        print("МЕТОД БАЗЫ РАЗЛОЖЕНИЯ")
        print("=" * 78)
        print(f"первоначальная база разложения: B = {B}")
        print(f"({len(B)} элементов: -1 и простые числа до 43)")
        print()
        print(f"испытано показателей u = 1..{u_max}; найдено {len(relations)} "
              f"B-гладких значений a^u (частота {len(relations) / n_trials:.1%})")
        print(f"элементы базы, не встретившиеся ни в одном разложении: {unused}")
        print(f"изменённая база: B' = {B_active}  ({len(B_active)} элементов)")
        print("обоснование: неиспользованные элементы не входят ни в одно")
        print("уравнение системы; их логарифмы остались бы неопределёнными")
        print("лишними неизвестными, поэтому они исключаются из базы.")
        print()
        print("B-гладкие значения a^u (mod p) и их разложения:")
        for (uu, vv, vec2) in relations:
            print(f"    u = {uu:3d}:  a^u = {vv:6d} = {format_vec(vec2, B)}")
        print()
        print("векторы показателей по активной базе B':")
        head = "  u   | " + " ".join(f"{pr:>4}" for pr in B_active)
        print(head)
        print("-" * len(head))
        for (uu, vv, vec2) in relations:
            print(f" {uu:4d} | " + " ".join(f"{vec2[j]:>4}" for j in active))
        print()
        print(f"решение системы гауссовым исключением по модулю q = {q}")
        print("(собственная реализация, без сторонних библиотек):")
        for j, pr in enumerate(B_active):
            print(f"    log_{a}({pr}) = y_{pr} = {y[j]} (mod {q})")
        print()
        print(f"подбор показателя v: b^v B'-гладко при v = {v}")
        print(f"    b^{v} = {pow(b, v, p)} = {format_vec(vec_b, B_active)}")
        print(f"    вектор показателей: {vec_b}")
        print()
        print(f"правая часть: {v}*x = sum f_j*y_j = {C} (mod {q})")
        print(f"сравнение: {v}*x = {C} (mod {q})")
        print(f"метод решения: расширенный алгоритм Евклида, "
              f"v^(-1) = {inv_mod(v, q)} (mod {q})")
        print(f"ответ: x = {x}")
        print(f"время работы: {elapsed * 1000:.1f} мс")
        print(f"проверка: {a}^{x} mod {p} = {pow(a, x, p)} = b "
              f"({'ок' if pow(a, x, p) == b else 'ОШИБКА'})")
    return {"x": x, "B": B, "B_active": B_active, "unused": unused,
            "relations": relations, "u_max": u_max, "y": y, "v": v,
            "vec_b": vec_b, "C": C, "elapsed": elapsed}


# ================================================================ 4б. метод базы
#                                           разложения (большое q - числа варианта)
def sieve_primes(limit):
    """Все простые числа до limit (решето Эратосфена)."""
    bs = bytearray([1]) * (limit + 1)
    bs[0:2] = b"\x00\x00"
    for i in range(2, isqrt(limit) + 1):
        if bs[i]:
            bs[i * i:: i] = bytearray(len(bs[i * i:: i]))
    return [i for i in range(2, limit + 1) if bs[i]]


def build_chunks(primes, size=64):
    """Блоки простых чисел базы с их произведениями: проверка B-гладкости
    выполняется через вычисление НОД с произведением блока простых."""
    chunks = []
    for i in range(0, len(primes), size):
        prs = primes[i:i + size]
        prod = 1
        for l in prs:
            prod *= l
        chunks.append((prs, prod))
    return chunks


def smooth_chunked(n, chunks, p):
    """B-гладкость числа n или p - n по базе из блоков chunks.

    Возвращает (sign, словарь {простое: показатель}) либо (0, None), если
    ни n, ни p - n не B-гладки; sign = 1 соответствует разложению числа
    p - n (в нём участвует множитель -1 базы).
    """
    for sign in (0, 1):
        num = n if sign == 0 else p - n
        vec = {}
        for prs, prod in chunks:
            if num == 1:
                break
            if gcd(num, prod) == 1:
                continue
            for l in prs:
                if num % l == 0:
                    e = 0
                    while num % l == 0:
                        num //= l
                        e += 1
                    vec[l] = e
        if num == 1:
            return sign, vec
    return 0, None


def gauss_solve_modq(rows, ncols, q):
    """Гауссово исключение по модулю q: прямой ход + обратная подстановка.

    rows - список расширенных строк длины ncols + 1. Возвращает список
    решений длины ncols либо None, если ранг меньше числа неизвестных.
    """
    A = [row[:] for row in rows]
    m = len(A)
    piv_cols = []
    r0 = 0
    for col in range(ncols):
        piv = None
        for r in range(r0, m):
            if A[r][col]:
                piv = r
                break
        if piv is None:
            return None               # неполный ранг
        A[r0], A[piv] = A[piv], A[r0]
        inv = pow(A[r0][col], -1, q)
        Ar = A[r0]
        if inv != 1:
            Ar = [v * inv % q for v in Ar]
            A[r0] = Ar
        for r in range(r0 + 1, m):
            f = A[r][col]
            if f:
                A[r] = [(x - f * y) % q for x, y in zip(A[r], Ar)]
        piv_cols.append(col)
        r0 += 1
        if r0 == m:
            break
    sol = [0] * ncols                 # обратная подстановка
    for i in range(r0 - 1, -1, -1):
        c = piv_cols[i]
        row = A[i]
        s = row[ncols]
        for j in range(i + 1, r0):
            c2 = piv_cols[j]
            if row[c2]:
                s -= row[c2] * sol[c2]
        sol[c] = s % q
    return sol


def index_calculus_big(p, a, b, q, limit=10000, seed=1, verbose=True):
    """Метод базы разложения при большом q (здесь p = 2q + 1, q ~ 10^20).

    База B = {-1, 2, 3, ..., все простые <= limit}. Показатели u выбираются
    случайно (датчик с фиксированным seed - воспроизводимость), значения
    a^u (mod p) и p - a^u (mod p) проверяются на B-гладкость (проверка
    быстрая - через НОД с произведениями блоков базы). Сбор отношений
    продолжается, пока их число не превысит число неизвестных с запасом,
    учитывающим одноразовые (встретившиеся в единственном отношении)
    элементы базы: их столбцы вырождены, и запас уравнений обязан их
    перекрыть. Система линейных сравнений по активной базе решается
    гауссовым исключением по модулю q, затем подбирается v с B'-гладким
    b^v (mod p) и решается сравнение v*x = c*y_(-1) + sum f_j*y_j (mod q).
    """
    t0 = time.perf_counter()
    primes = sieve_primes(limit)
    chunks = build_chunks(primes)
    rng = random.Random(seed)
    relations = []                    # (u, sign, словарь показателей, значение)
    trials = 0
    target = 800                      # стартовое число отношений
    next_note = 100
    while True:
        while len(relations) < target:
            u = rng.randrange(1, q)
            r = pow(a, u, p)
            trials += 1
            sign, vec = smooth_chunked(r, chunks, p)
            if vec is not None:
                relations.append((u, sign, vec, r))
                if len(relations) >= next_note and verbose:
                    print(f"  собрано {len(relations)} отношений "
                          f"(испытаний {trials}, частота "
                          f"{len(relations) / trials:.2e}, "
                          f"{time.perf_counter() - t0:.0f} с)")
                    next_note += 100
        distinct = set()
        cnt = {}
        for (_, _, vec, _) in relations:
            distinct.update(vec)
            for pr in vec:
                cnt[pr] = cnt.get(pr, 0) + 1
        singles = sum(1 for pr, c in cnt.items() if c == 1)
        # цель: запас уравнений с учётом одноразовых элементов базы
        # (столбцы-синглеты вырождены; пары синглетов в одном отношении
        # уменьшают ранг, поэтому запас берётся не меньше 2*синглетов)
        need = max(len(distinct) + 80, len(distinct) + 2 * singles)
        if verbose:
            print(f"  отношений {len(relations)}, неизвестных {len(distinct)}, "
                  f"одноразовых {singles}, цель {need}")
        if len(relations) >= need:    # запас уравнений обеспечен
            break
        target = need                  # добираем до запаса
    t_collect = time.perf_counter() - t0

    def build_system():
        """Матрица системы по текущему набору отношений."""
        distinct = set()
        for (_, _, vec, _) in relations:
            distinct.update(vec)
        B_active = sorted(distinct)
        m1 = any(sign == 1 for (_, sign, _, _) in relations)
        shift = 1 if m1 else 0        # столбец 0 занимает -1
        col = {pr: j + shift for j, pr in enumerate(B_active)}
        ncols = len(B_active) + shift
        rows = []
        for (u, sign, vec, _) in relations:
            row = [0] * (ncols + 1)
            if m1:
                row[0] = sign
            for pr, e in vec.items():
                row[col[pr]] = e
            row[ncols] = u % q
            rows.append(row)
        return B_active, m1, col, ncols, rows

    t1 = time.perf_counter()
    y = None
    for attempt in range(6):
        B_active, minus1, col, ncols, rows = build_system()
        y = gauss_solve_modq(rows, ncols, q)
        if y is not None:
            break
        if verbose:                    # неполный ранг - добираем уравнения
            print("  ранг системы меньше числа неизвестных - "
                  "добавляется ещё 300 уравнений")
        need_more = len(relations) + 300
        while len(relations) < need_more:
            u = rng.randrange(1, q)
            r = pow(a, u, p)
            trials += 1
            sign, vec = smooth_chunked(r, chunks, p)
            if vec is not None:
                relations.append((u, sign, vec, r))
    t_gauss = time.perf_counter() - t1
    if y is None:
        raise RuntimeError("не удалось решить систему (неполный ранг)")

    # --- подбор v: b^v (mod p) B'-гладко (проверяется и p - b^v)
    chunks_active = build_chunks(B_active)
    v = 0
    while True:
        v += 1
        val_b = pow(b, v, p)
        sign_b, vec_b = smooth_chunked(val_b, chunks_active, p)
        if vec_b is not None and (sign_b == 0 or minus1):
            break
    C = 0
    if minus1:
        C += sign_b * y[0]
    for pr, e in vec_b.items():
        C += e * y[col[pr]]
    C %= q
    sols = solve_linear_congruence(v, C, q)
    x = next(s for s in sols if 1 < s < q and pow(a, s, p) == b)
    elapsed = time.perf_counter() - t0

    def fmt_dec(sign, vec):
        parts = ["-1"] if sign else []
        for pr in sorted(vec):
            e = vec[pr]
            parts.append(str(pr) if e == 1 else f"{pr}^{e}")
        return "*".join(parts)

    unused = [pr for pr in primes if pr not in
              {pr for (_, _, vec, _) in relations for pr in vec}]
    y_map = {pr: y[col[pr]] for pr in (2, 3, 5, 7, 11, 13) if pr in col}

    if verbose:
        print("=" * 78)
        print("МЕТОД БАЗЫ РАЗЛОЖЕНИЯ")
        print("=" * 78)
        print(f"база разложения: B = {{-1, 2, 3, ..., простые до {limit}}}")
        print(f"({len(primes) + 1} элементов; показатели u выбираются случайно, "
              f"датчик с seed = {seed})")
        print()
        print(f"испытано случайных показателей u: {trials}; найдено "
              f"{len(relations)} B-гладких значений a^u (частота "
              f"{len(relations) / trials:.2e})")
        print(f"элементы базы, не встретившиеся ни в одном разложении: "
              f"{len(unused)} из {len(primes)}")
        if unused:
            print(f"  (наименьший {min(unused)}, наибольший {max(unused)}; "
                  f"первые: {unused[:8]}, последние: {unused[-5:]})")
        print(f"изменённая база: B' - {ncols} элементов: "
              f"{len(B_active)} простых и -1 (встретился)" if minus1 else
              f"изменённая база: B' - {len(B_active)} простых "
              f"(-1 не встретился)")
        print(f"  (первые 10: {B_active[:10]}; последние 5: {B_active[-5:]})")
        print()
        print("первые 5 найденных отношений (u: a^u mod p = разложение):")
        for (u, sign, vec, r) in relations[:5]:
            print(f"    u = {u}: a^u = {r} = {fmt_dec(sign, vec)}")
        print("последние 5 отношений:")
        for (u, sign, vec, r) in relations[-5:]:
            print(f"    u = {u}: a^u = {r} = {fmt_dec(sign, vec)}")
        print()
        print(f"гауссово исключение по модулю q (система из {len(rows)} "
              f"уравнений с {ncols} неизвестными), {t_gauss:.1f} с")
        if minus1:
            print(f"    log_{a}(-1) = y_0 = {y[0]} (mod q)")
        for pr in sorted(y_map):
            print(f"    log_{a}({pr}) = {y_map[pr]} (mod q)")
        print()
        print(f"подбор показателя v: b^v B'-гладко при v = {v}")
        print(f"    b^{v} = {pow(b, v, p)} = {fmt_dec(sign_b, vec_b)}")
        print()
        print(f"сравнение: {v}*x = {C} (mod q)")
        print(f"метод решения: расширенный алгоритм Евклида, "
              f"v^(-1) = {inv_mod(v, q)} (mod q)")
        print(f"ответ: x = {x}")
        print(f"время: сбор отношений {t_collect:.0f} с, гауссово "
              f"исключение {t_gauss:.0f} с, всего {elapsed:.0f} с")
        print(f"проверка: {a}^{x} mod {p} = {pow(a, x, p)} = b "
              f"({'ок' if pow(a, x, p) == b else 'ОШИБКА'})")
    return {"x": x, "limit": limit, "seed": seed, "trials": trials,
            "n_relations": len(relations), "rate": len(relations) / trials,
            "n_primes_full": len(primes), "n_unused": len(unused),
            "unused_min": min(unused) if unused else None,
            "unused_max": max(unused) if unused else None,
            "ncols": ncols, "n_active_primes": len(B_active),
            "minus1": minus1, "y_minus1": y[0] if minus1 else None,
            "y_map": y_map, "v": v, "C": C, "sign_b": sign_b,
            "vec_b": vec_b, "b_pow_v": pow(b, v, p),
            "t_collect": t_collect, "t_gauss": t_gauss, "elapsed": elapsed,
            "first_rels": [(u, r, fmt_dec(s, vc)) for (u, s, vc, r) in
                           relations[:5]],
            "last_rels": [(u, r, fmt_dec(s, vc)) for (u, s, vc, r) in
                          relations[-5:]]}


# ================================================================ главная программа
def main():
    ap = argparse.ArgumentParser(
        description="Лабораторная работа 4: дискретное логарифмирование "
                    "в конечном поле (ро-метод Полларда, метод Гельфонда, "
                    "метод базы разложения).")
    ap.add_argument("--p", type=int, default=993121,
                    help="простое число p (по умолчанию - пример учебника)")
    ap.add_argument("--a", type=int, default=4096,
                    help="основание a порядка q по модулю p")
    ap.add_argument("--b", type=int, default=230611,
                    help="аргумент логарифма b")
    ap.add_argument("--q", type=int, default=2069,
                    help="порядок элемента a (простое число)")
    ap.add_argument("--index-limit", type=int, default=10000,
                    help="граница простых чисел базы разложения при большом q")
    ap.add_argument("--rho-max-iters", type=int, default=2 * 10 ** 6,
                    help="лимит итераций ро-метода")
    ap.add_argument("--gelfond-max-entries", type=int, default=10 ** 7,
                    help="лимит объёма базы данных метода Гельфонда")
    ap.add_argument("--seed", type=int, default=1,
                    help="зерно датчика случайных показателей")
    ap.add_argument("--out", type=str, default="scripts/results.json",
                    help="файл для сохранения результатов (JSON)")
    args = ap.parse_args()
    p, a, b, q = args.p, args.a, args.b, args.q

    results = {"params": {"p": p, "a": a, "b": b, "q": q}}
    small = q <= BRUTE_LIMIT
    threshold = 500000 if p == 993121 else p // 2   # порог ветвления ~ p/2

    x_ctrl = check_data(p, a, b, q)
    results["x_ctrl"] = x_ctrl
    print()
    r1 = pollard_rho(p, a, b, q, threshold, args.rho_max_iters)
    if not r1["collided"]:
        report_rho_no_collision(r1, p, a, b, q)
    results["rho"] = r1
    print()
    r2 = gelfond(p, a, b, q, args.gelfond_max_entries)
    results["gelfond"] = r2
    print()
    if small:
        r3 = index_calculus_small(p, a, b, q)
    else:
        r3 = index_calculus_big(p, a, b, q, args.index_limit, args.seed)
    results["ic"] = r3
    print()
    print("=" * 78)
    print("ИТОГИ")
    print("=" * 78)
    if small:
        print(f"контрольное значение (перебор):  x = {x_ctrl}")
        print(f"ро-метод Полларда:               x = {r1['x']}")
        print(f"метод Гельфонда:                 x = {r2['x']}")
        print(f"метод базы разложения:           x = {r3['x']}")
        print(f"результаты всех методов совпали: "
              f"{x_ctrl == r1['x'] == r2['x'] == r3['x']}")
    else:
        print(f"проверка ответа: {a}^{r3['x']} mod {p} = "
              f"{pow(a, r3['x'], p)} = b: "
              f"{pow(a, r3['x'], p) == b}")
        print("ро-метод Полларда: коллизия не найдена за "
              f"{r1['iterations']} итераций (ожидание ~sqrt(pi*q/2) = "
              f"{r1.get('expected_iters', 0):.2e})")
        print("метод Гельфонда: пропущен (база из "
              f"{r2['s']} записей, ~{r2['mem_bytes'] / 10 ** 12:.1f} ТБ)")
        print(f"метод базы разложения: x = {r3['x']} "
              f"({r3['n_relations']} отношений, {r3['elapsed']:.0f} с)")
    with open(args.out, "w", encoding="utf-8") as f:
        json.dump(results, f, ensure_ascii=False, indent=1, default=str)
    print(f"результаты сохранены в {args.out}")


if __name__ == "__main__":
    main()
