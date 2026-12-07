#include "my_string.h"
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include <math.h>

void print_result(const char* test_name, bool passed)
{
	printf("%s%s\n", passed ? "[OK]   " : "[FAIL] ", test_name);
}

int main(void)
{
	MyString str_t1 = MyString_create_fill(1000, 'a');
	MyString str_t2 = MyString_create_cstr("1234567890");
	MyString_pstr(&str_t1);
	MyString_assign_copy(&str_t1, &str_t2);
	MyString_insert_count(&str_t1, 3, "****", 3);
	MyString_pstr(&str_t1);

	MyString str = MyString_create();
	MyString_pstr(&str);

	MyString str2 = MyString_create_cstr("Hello world!");
	MyString_pstr(&str2);

	const char* s_str = "hello";
	MyString str3 = MyString_create_cstr(s_str);
	MyString_pstr(&str3);

	MyString s_str1 = MyString_create_cstr("hello");
	MyString str4 = MyString_create_copy(&s_str1);
	MyString_pstr(&str4);

	MyString str5 =
		MyString_create_cstr_count("hello", 4);
	MyString_pstr(&str5);

	MyString str6 =
		MyString_create_cstr_count("hello", 4);
	MyString_pstr(&str6);

	MyString str7_tmp = MyString_create_cstr("hello");
	MyString str7 =
		MyString_create_cstr_count(MyString_c_str(&str7_tmp), 4);
	MyString_destroy(&str7_tmp);
	MyString_pstr(&str7);

	MyString str8 = MyString_create_fill(5, '!');
	MyString_pstr(&str8);

	MyString str_clear = MyString_create_cstr("Hello world!");
	MyString_pstr(&str_clear);
	MyString_clear(&str_clear);
	MyString_pstr(&str_clear);

	MyString str_shrink = MyString_create_cstr("Hello world!");
	MyString_pstr(&str_shrink);
	MyString_erase(&str_shrink, 5, 6);
	MyString_pstr(&str_shrink);
	MyString_shrink_to_fit(&str_shrink);
	MyString_pstr(&str_shrink);

	MyString str_eq = MyString_create();
	MyString_assign_cstr(&str_eq, "hello");
	MyString_pstr(&str_eq);
	MyString_assign_cstr(&str_eq, "hello std::string");
	MyString_pstr(&str_eq);
	MyString str_eq_tmp = MyString_create_cstr("hello MyString");
	MyString_assign_copy(&str_eq, &str_eq_tmp);
	MyString_pstr(&str_eq);

	MyString str_eq_char = MyString_create();
	MyString_assign_char(&str_eq_char, '!');
	MyString_pstr(&str_eq_char);

	MyString str_cstr = MyString_create_cstr("str");
	printf("%s\n", MyString_c_str(&str_cstr));

	printf("%d\n", MyString_size(&str2));

	printf("%d\n", MyString_capacity(&str2));

	printf("%d\n", MyString_empty(&str2));
	printf("%d\n", MyString_empty(&str));

	MyString str_insert = MyString_create_cstr("aaaaa");
	MyString_insert_char(&str_insert, 0, 1, '!');
	MyString_pstr(&str_insert);
	MyString_insert_char(&str_insert, 3, 2, '@');
	MyString_pstr(&str_insert);

	MyString_assign_cstr(&str_insert, "aaaaa");
	MyString_insert(&str_insert, 1, "@@@@@");
	MyString_pstr(&str_insert);

	MyString_assign_cstr(&str_insert, "aaaaa");
	MyString_insert(&str_insert, 1, "@@@@@");
	MyString_pstr(&str_insert);

	MyString_assign_cstr(&str_insert, "aaaaa");
	MyString tmp = MyString_create_cstr("@@@@@");
	MyString_insert(&str_insert, 1, MyString_c_str(&tmp));
	MyString_pstr(&str_insert);

	MyString_assign_cstr(&str_insert, "aaaaa");
	MyString_insert_count(&str_insert, 1, "@@@@@",
						  2);
	MyString_pstr(&str_insert);

	MyString_assign_cstr(&str_insert, "aaaaa");
	MyString_insert_sub(&str_insert, 1, "abcde", 1,
						2);
	MyString_pstr(&str_insert);

	MyString str_append = MyString_create();
	MyString_append_char(&str_append, 3, '!');
	MyString_pstr(&str_append);
	printf("%s\n", MyString_c_str(&str_append));
	MyString_append_char(&str_append, 3, '@');
	MyString_pstr(&str_append);

	MyString_assign_cstr(&str2, "Hello world!");
	MyString_erase(&str2, 5, 6);
	MyString_pstr(&str2);

	MyString str_repl = MyString_create_cstr("hello amazing world");
	MyString_replace(&str_repl, 6, 7, "wonderful");
	MyString_pstr(&str_repl);

	MyString_assign_cstr(&str_repl, "hello amazing world");
	MyString_replace_count(&str_repl, 6, 7,
						   "wonderful", 6);
	MyString_pstr(&str_repl);

	MyString_assign_cstr(&str_repl, "hello amazing world");
	MyString_replace_sub(&str_repl, 6, 7,
						 "wonderful", 1, 2);
	MyString_pstr(&str_repl);

	MyString str_sub = MyString_create_cstr("hello amazing world");
	MyString substr = MyString_create();
	MyString_destroy(&substr);
	substr = MyString_substr(&str_sub, 6);
	MyString_pstr(&substr);

	MyString_assign_cstr(&str_sub, "hello amazing world");
	MyString_destroy(&substr);
	substr = MyString_substr_count(&str_sub, 6, 7);
	MyString_pstr(&substr);

	MyString left = MyString_create_cstr("hel");
	MyString right = MyString_create_cstr("lo");
	MyString r = MyString_create();
	MyString_destroy(&r);
	r = MyString_add(&left, MyString_c_str(&right));
	MyString_pstr(&left);
	MyString_pstr(&right);
	MyString_pstr(&r);

	MyString_add_assign(&left, MyString_c_str(&right));
	MyString_pstr(&left);
	MyString_pstr(&right);

	MyString str_brac = MyString_create_cstr("hello");
	printf("%c\n", *MyString_at_index(&str_brac, 2));
	*MyString_at_index(&str_brac, 2) = 'L';
	MyString_pstr(&str_brac);

	MyString a = MyString_create_cstr("abcd");
	MyString b = MyString_create_cstr("abce");
	printf("%d%d\n", MyString_compare(&a, &b), MyString_compare(&b, &a));
	printf("%d%d%d%d%d%d\n", MyString_equal(&a, &b),
		   MyString_not_equal(&a, &b), MyString_greater(&a, &b),
		   MyString_greater_equal(&a, &b), MyString_less(&a, &b),
		   MyString_less_equal(&a, &b));

	MyString str_find = MyString_create_cstr("hello");
	MyString_assign_cstr(&str_find, "hello amazing world");
	printf("%d\n",
		   MyString_find(&str_find, "amazing"));

	MyString str_num = MyString_create_int(0x12345678);
	MyString_pstr(&str_num);

	MyString str_float = MyString_create_float(0.05f);
	MyString_pstr(&str_float);

	MyString_assign_move(&str_num, &str_float);
	MyString_pstr(&str_num);

	printf("%c\n", MyString_at(&str_find, 0));

	MyString str_tofloat = MyString_create_float(0.05f);
	MyString str_toint = MyString_create_int(12345678);
	printf("%f\n", MyString_to_float(&str_tofloat));
	printf("%d\n", MyString_to_int(&str_toint));

	MyString_exception_handler_active = true;
	if (setjmp(MyString_exception_env) == 0)
	{
		printf("%f\n", MyString_to_float(&str_find));
	}
	else
	{
		printf("work exception to wrong transform\n");
	}
	MyString_exception_handler_active = false;

	printf("=== ТЕСТЫ ИТЕРАТОРОВ ===\n");

	// ---------- 1-2. begin() / end() ----------
	{
		MyString s = MyString_create_cstr("Hello");
		char result[64];
		int result_len = 0;
		for (MyString_iterator it = MyString_begin(&s); it != MyString_end(&s);
			 ++it)
			result[result_len++] = *it;
		result[result_len] = '\0';

		printf("begin()/end() обход: \"%s\" (ожидали \"Hello\")\n", result);
		print_result("begin()/end()", strcmp(result, "Hello") == 0);

		// Проверка модификации через iterator
		for (MyString_iterator it = MyString_begin(&s); it != MyString_end(&s);
			 ++it)
			*it = toupper((unsigned char)*it);
		printf("После модификации: \"%s\" (ожидали \"HELLO\")\n",
			   MyString_c_str(&s));
		print_result("iterator modification",
					 strcmp(MyString_c_str(&s), "HELLO") == 0);
		MyString_destroy(&s);
	}

	// ---------- 3-4. cbegin() / cend() ----------
	{
		MyString s = MyString_create_cstr("World");
		char result[64];
		int result_len = 0;
		for (MyString_const_iterator it = MyString_cbegin(&s);
			 it != MyString_cend(&s); ++it)
			result[result_len++] = *it;
		result[result_len] = '\0';

		printf("cbegin()/cend() обход: \"%s\" (ожидали \"World\")\n", result);
		print_result("cbegin()/cend()", strcmp(result, "World") == 0);
		// *it = 'X'; // <-- должно НЕ компилироваться, если раскомментировать
		MyString_destroy(&s);
	}

	// ---------- 5-6. rbegin() / rend() ----------
	{
		MyString s = MyString_create_cstr("Hello");
		char result[64];
		int result_len = 0;
		for (MyString_reverse_iterator it = MyString_rbegin(&s);
			 it != MyString_rend(&s); --it)
			result[result_len++] = *it;
		result[result_len] = '\0';

		printf("rbegin()/rend() обход: \"%s\" (ожидали \"olleH\")\n", result);
		print_result("rbegin()/rend()", strcmp(result, "olleH") == 0);

		// Проверка модификации через reverse_iterator
		MyString s2 = MyString_create_cstr("abc");
		for (MyString_reverse_iterator it = MyString_rbegin(&s2);
			 it != MyString_rend(&s2); --it)
			*it = toupper((unsigned char)*it);
		printf("После модификации reverse: \"%s\" (ожидали \"ABC\")\n",
			   MyString_c_str(&s2));
		print_result("reverse_iterator modification",
					 strcmp(MyString_c_str(&s2), "ABC") == 0);
		MyString_destroy(&s);
		MyString_destroy(&s2);
	}

	// ---------- 7-8. rcbegin() / rcend() ----------
	{
		MyString s = MyString_create_cstr("Hello");
		char result[64];
		int result_len = 0;
		for (MyString_const_reverse_iterator it = MyString_rcbegin(&s);
			 it != MyString_rcend(&s); --it)
			result[result_len++] = *it;
		result[result_len] = '\0';

		printf("rcbegin()/rcend() обход: \"%s\" (ожидали \"olleH\")\n",
			   result);
		print_result("rcbegin()/rcend()", strcmp(result, "olleH") == 0);
		// *it = 'X'; // <-- должно НЕ компилироваться, если раскомментировать
		MyString_destroy(&s);
	}

	// ---------- Проверка на пустой строке (граничный случай) ----------
	{
		MyString s = MyString_create();
		int count = 0;
		for (MyString_iterator it = MyString_begin(&s); it != MyString_end(&s);
			 ++it)
			++count;
		printf("begin()/end() на пустой строке, итераций: %d (ожидали 0)\n",
			   count);
		print_result("empty string forward", count == 0);
		MyString_destroy(&s);
	}

	// ---------- insert/erase/replace/at через iterator ----------
	{
		MyString s = MyString_create_cstr("Hello");
		MyString_iterator it = MyString_begin(&s);
		++it;
		++it; // указывает на второй 'l' (индекс 2)
		MyString_insert_it_char(&s, it, 3, 'X');
		printf("insert(iterator, 3, 'X') в \"Hello\" на индекс 2: \"%s\" "
			   "(ожидали \"HeXXXllo\")\n",
			   MyString_c_str(&s));
		print_result("insert(iterator)",
					 strcmp(MyString_c_str(&s), "HeXXXllo") == 0);
		MyString_destroy(&s);
	}
	{
		MyString s = MyString_create_cstr("Hello");
		MyString_iterator it = MyString_begin(&s);
		++it; // индекс 1 ('e')
		MyString_erase_it(&s, it, 2);
		printf("erase(iterator, 2) из \"Hello\" на индекс 1: \"%s\" (ожидали "
			   "\"Hlo\")\n",
			   MyString_c_str(&s));
		print_result("erase(iterator)", strcmp(MyString_c_str(&s), "Hlo") == 0);
		MyString_destroy(&s);
	}
	{
		MyString s = MyString_create_cstr("Hello");
		MyString_iterator it = MyString_begin(&s);
		char c = MyString_at_it(&s, it);
		printf("at(begin()) = '%c' (ожидали 'H')\n", c);
		print_result("at(iterator)", c == 'H');
		MyString_destroy(&s);
	}
	{
		MyString s = MyString_create_cstr("Hello World");
		MyString_const_iterator it = MyString_cbegin(&s);
		for (int i = 0; i < 6; ++i)
			++it; // индекс 6 -> "World"
		MyString sub = MyString_substr_it(&s, it);
		printf("substr(iterator) от индекса 6: \"%s\" (ожидали \"World\")\n",
			   MyString_c_str(&sub));
		print_result("substr(const_iterator)",
					 strcmp(MyString_c_str(&sub), "World") == 0);
		MyString_destroy(&sub);
		MyString_destroy(&s);
	}

	printf("\n=== ОСТАЛЬНЫЕ ФУНКЦИИ ===\n");

	// ---------- MyString(MyString&&) — move-конструктор ----------
	{
		MyString original = MyString_create_cstr("MoveMe");
		const char* original_ptr = MyString_c_str(&original);

		MyString moved = MyString_create_move(&original);

		printf("Move-конструктор: moved = \"%s\" (ожидали \"MoveMe\")\n",
			   MyString_c_str(&moved));
		print_result("move constructor value",
					 strcmp(MyString_c_str(&moved), "MoveMe") == 0);

		printf("После move, original.size() = %d (ожидали 0)\n",
			   MyString_size(&original));
		print_result("move constructor leaves source empty",
					 MyString_size(&original) == 0);
		(void)original_ptr;
		MyString_destroy(&moved);
		MyString_destroy(&original);
	}

	// ---------- MyString(int32_t) — число в строку ----------
	{
		MyString s = MyString_create_int(12345);
		printf("MyString(12345) = \"%s\" (ожидали \"12345\")\n",
			   MyString_c_str(&s));
		print_result("int constructor positive",
					 strcmp(MyString_c_str(&s), "12345") == 0);

		MyString s_neg = MyString_create_int(-42);
		printf("MyString(-42) = \"%s\" (ожидали \"-42\")\n",
			   MyString_c_str(&s_neg));
		print_result("int constructor negative",
					 strcmp(MyString_c_str(&s_neg), "-42") == 0);
		MyString_destroy(&s);
		MyString_destroy(&s_neg);
	}

	// ---------- MyString(float) — float в строку ----------
	{
		MyString s = MyString_create_float(3.14f);
		printf("MyString(3.14f) = \"%s\" (ожидали что-то вроде "
			   "\"3.14...\")\n",
			   MyString_c_str(&s));
		// Точное сравнение зависит от реализации округления, поэтому просто
		// выводим
		MyString_destroy(&s);
	}
	{
		MyString s = MyString_create_float(0.05f);
		printf("MyString(0.05f) = \"%s\" (ожидали что-то вроде "
			   "\"0.05...\")\n",
			   MyString_c_str(&s));
		MyString_destroy(&s);
	}

	// ---------- operator=(MyString&&) — move-присваивание ----------
	{
		MyString a = MyString_create_cstr("First");
		MyString b = MyString_create_cstr("Second");
		MyString_assign_move(&b, &a);

		printf("После move-присваивания b = \"%s\" (ожидали \"First\")\n",
			   MyString_c_str(&b));
		print_result("move assignment value",
					 strcmp(MyString_c_str(&b), "First") == 0);

		printf("После move-присваивания a.size() = %d (ожидали 0)\n",
			   MyString_size(&a));
		print_result("move assignment leaves source empty",
					 MyString_size(&a) == 0);
		MyString_destroy(&a);
		MyString_destroy(&b);
	}

	// ---------- at(index) ----------
	{
		MyString s = MyString_create_cstr("Test");
		char c = MyString_at(&s, 1);
		printf("at(1) для \"Test\" = '%c' (ожидали 'e')\n", c);
		print_result("at(index) valid", c == 'e');

		volatile int threw = 0;
		MyString_exception_handler_active = true;
		if (setjmp(MyString_exception_env) == 0)
		{
			MyString_at(&s, 100); // индекс за пределами строки
		}
		else
		{
			threw = 1;
		}
		MyString_exception_handler_active = false;
		printf("at(100) выбросил исключение: %s (ожидали да)\n",
			   threw ? "да" : "нет");
		print_result("at(index) throws on invalid index", threw);
		MyString_destroy(&s);
	}

	// ---------- to_int() ----------
	{
		MyString s = MyString_create_cstr("123");
		int result = MyString_to_int(&s);
		printf("to_int() для \"123\" = %d (ожидали 123)\n", result);
		print_result("to_int() positive", result == 123);
		MyString_destroy(&s);
	}

	// ---------- to_float() ----------
	{
		MyString s = MyString_create_cstr("3.14");
		float result = MyString_to_float(&s);
		printf("to_float() для \"3.14\" = %f (ожидали ~3.14)\n", result);
		print_result("to_float()", fabsf(result - 3.14f) < 0.01f);
		MyString_destroy(&s);
	}

	printf("\n=== ТЕСТЫ operator<< / operator>> ===\n");

	const char* io_test_file = "mystring_io_test.txt";

	// ---------- operator<<(ofstream, MyString) ----------
	{
		MyString to_write = MyString_create_cstr("Hello, file!");
		{
			FILE* out = fopen(io_test_file, "w");
			MyString_write(out, &to_write);
			fclose(out);
		}

		FILE* check = fopen(io_test_file, "r");
		char raw[256];
		size_t raw_len = fread(raw, 1, sizeof(raw) - 1, check);
		raw[raw_len] = '\0';
		fclose(check);

		printf("operator<< записал в файл: \"%s\" (ожидали \"Hello, "
			   "file!\")\n",
			   raw);
		print_result("operator<<(ofstream, MyString)",
					 strcmp(raw, "Hello, file!") == 0);
		MyString_destroy(&to_write);
	}

	// ---------- operator>>(ifstream, MyString): чтение нескольких "слов"
	// ----------
	{
		{
			FILE* out = fopen(io_test_file, "w");
			fputs("   first   second\tthird ", out);
			fclose(out);
		}

		FILE* in = fopen(io_test_file, "r");
		MyString w1 = MyString_create();
		MyString w2 = MyString_create();
		MyString w3 = MyString_create();
		MyString_read(in, &w1);
		MyString_read(in, &w2);
		MyString_read(in, &w3);
		fclose(in);

		printf("operator>> прочитал: \"%s\", \"%s\", \"%s\"\n",
			   MyString_c_str(&w1), MyString_c_str(&w2),
			   MyString_c_str(&w3));
		print_result(
			"operator>>(ifstream, MyString) #1 (пропуск пробелов в начале)",
			strcmp(MyString_c_str(&w1), "first") == 0);
		print_result(
			"operator>>(ifstream, MyString) #2 (несколько слов подряд)",
			strcmp(MyString_c_str(&w2), "second") == 0);
		print_result("operator>>(ifstream, MyString) #3 (разделитель - таб)",
					 strcmp(MyString_c_str(&w3), "third") == 0);
		MyString_destroy(&w1);
		MyString_destroy(&w2);
		MyString_destroy(&w3);
	}

	// ---------- operator>>: конец файла посреди чтения ----------
	{
		{
			FILE* out = fopen(io_test_file, "w");
			fputs("onlyword", out);
			fclose(out);
		}

		FILE* in = fopen(io_test_file, "r");
		MyString w = MyString_create();
		MyString_read(in, &w);
		printf("operator>> без пробела до EOF: \"%s\" (ожидали "
			   "\"onlyword\")\n",
			   MyString_c_str(&w));
		print_result("operator>> дочитывает слово до EOF",
					 strcmp(MyString_c_str(&w), "onlyword") == 0);
		fclose(in);
		MyString_destroy(&w);
	}

	// ---------- Круговой прогон: operator<< затем operator>> ----------
	{
		MyString original = MyString_create_cstr("roundtrip");
		{
			FILE* out = fopen(io_test_file, "w");
			MyString_write(out, &original);
			fclose(out);
		}

		MyString restored = MyString_create();
		FILE* in = fopen(io_test_file, "r");
		MyString_read(in, &restored);
		fclose(in);

		printf("round-trip << / >>: \"%s\" (ожидали \"roundtrip\")\n",
			   MyString_c_str(&restored));
		print_result("operator<< / operator>> round-trip",
					 MyString_equal(&restored, &original));
		MyString_destroy(&restored);
		MyString_destroy(&original);
	}

	remove(io_test_file);

	printf("\n=== ТЕСТЫ find() (алгоритм Ахо-Корасика) ===\n");

	// ---------- Базовые случаи (уже проверялись выше, но проверим явно)
	// ----------
	{
		MyString s = MyString_create_cstr("hello amazing world amazing");
		print_result("find: первое вхождение",
					 MyString_find(&s, "amazing") ==
						 6);
		print_result("find: поиск с индекса",
					 MyString_find_from(&s, "amazing",
										7) == 20);
		print_result("find: образец не найден",
					 MyString_find(&s, "notfound") ==
						 -1);
		print_result("find: пустой образец возвращает 0",
					 MyString_find(&s, "") == 0);
		MyString_destroy(&s);
	}

	// ---------- Перекрывающиеся вхождения: ключевая проверка для
	// суффиксных ссылок автомата Ахо-Корасика ----------
	{
		MyString s = MyString_create_cstr("aaaaaa");
		print_result("find: перекрытие 'aa' от начала",
					 MyString_find(&s, "aa") == 0);
		print_result("find: перекрытие 'aa' от индекса 1",
					 MyString_find_from(&s, "aa", 1) ==
						 1);
		print_result("find: перекрытие 'aa' от индекса 5",
					 MyString_find_from(&s, "aa", 5) ==
						 -1);

		MyString s2 = MyString_create_cstr("abababab");
		print_result("find: перекрытие 'abab' от 0",
					 MyString_find(&s2, "abab") == 0);
		print_result("find: перекрытие 'abab' от 1",
					 MyString_find_from(&s2, "abab",
										1) == 2);
		MyString_destroy(&s);
		MyString_destroy(&s2);
	}

	// ---------- Образец в начале / в конце / из одного символа ----------
	{
		MyString s = MyString_create_cstr("abcdef");
		print_result("find: образец в начале строки",
					 MyString_find(&s, "abc") == 0);
		print_result("find: образец в конце строки",
					 MyString_find(&s, "def") == 3);
		print_result("find: образец из одного символа",
					 MyString_find(&s, "c") == 2);
		MyString_destroy(&s);
	}

	// ---------- Образец длиннее строки / равен строке целиком ----------
	{
		MyString s = MyString_create_cstr("abc");
		print_result("find: образец длиннее строки",
					 MyString_find(&s, "abcdef") ==
						 -1);

		MyString s_exact = MyString_create_cstr("exact");
		print_result("find: образец равен всей строке",
					 MyString_find(&s_exact,
								   "exact") == 0);
		MyString_destroy(&s);
		MyString_destroy(&s_exact);
	}

	// ---------- Некорректный индекс должен бросать исключение ----------
	{
		MyString s = MyString_create_cstr("hello");
		volatile int threw = 0;
		MyString_exception_handler_active = true;
		if (setjmp(MyString_exception_env) == 0)
		{
			MyString_find_from(&s, "l", 100);
		}
		else
		{
			threw = 1;
		}
		MyString_exception_handler_active = false;
		printf("find с индексом за пределами строки выбросил "
			   "исключение: %s (ожидали да)\n",
			   threw ? "да" : "нет");
		print_result("find: исключение при некорректном индексе", threw);
		MyString_destroy(&s);
	}

	printf("\n=== ТЕСТЫ append(SOURCE_STR, ...) ===\n");

	// ---------- append(SOURCE_STR) ----------
	{
		MyString s = MyString_create();
		MyString_append(&s, "Hello ");
		MyString_append(&s, "world");
		printf("append(SOURCE_STR) x2: \"%s\" (ожидали \"Hello world\")\n",
			   MyString_c_str(&s));
		print_result("append(SOURCE_STR)",
					 strcmp(MyString_c_str(&s), "Hello world") == 0);
		MyString_destroy(&s);
	}

	// ---------- append(SOURCE_STR, int count) ----------
	{
		MyString s = MyString_create();
		MyString_append_count(&s, "Hello world", 6);
		printf("append(SOURCE_STR, count): \"%s\" (ожидали \"Hello \")\n",
			   MyString_c_str(&s));
		print_result("append(SOURCE_STR, count)",
					 strcmp(MyString_c_str(&s), "Hello ") == 0);
		MyString_destroy(&s);
	}

	// ---------- append(SOURCE_STR, int s_index, int count) ----------
	{
		MyString s = MyString_create();
		MyString_append_sub(&s, "Hello world", 6, 5);
		printf("append(SOURCE_STR, s_index, count): \"%s\" (ожидали \"world\")\n",
			   MyString_c_str(&s));
		print_result("append(SOURCE_STR, s_index, count)",
					 strcmp(MyString_c_str(&s), "world") == 0);
		MyString_destroy(&s);
	}

	printf("\n=== ТЕСТЫ insert(iterator, SOURCE_STR, ...) ===\n");

	// ---------- insert(iterator, SOURCE_STR) ----------
	{
		MyString s = MyString_create_cstr("aaaaa");
		MyString_iterator it = MyString_begin(&s);
		++it; // индекс 1
		MyString_insert_it(&s, it, "@@@@@");
		printf("insert(iterator, \"@@@@@\") на индекс 1: \"%s\" (ожидали "
			   "\"a@@@@@aaaa\")\n",
			   MyString_c_str(&s));
		print_result("insert(iterator, SOURCE_STR)",
					 strcmp(MyString_c_str(&s), "a@@@@@aaaa") == 0);
		MyString_destroy(&s);
	}

	// ---------- insert(iterator, SOURCE_STR, int count) ----------
	{
		MyString s = MyString_create_cstr("aaaaa");
		MyString_iterator it = MyString_begin(&s);
		++it; // индекс 1
		MyString_insert_it_count(&s, it, "@@@@@", 2);
		printf("insert(iterator, \"@@@@@\", 2) на индекс 1: \"%s\" (ожидали "
			   "\"a@@aaaa\")\n",
			   MyString_c_str(&s));
		print_result("insert(iterator, SOURCE_STR, count)",
					 strcmp(MyString_c_str(&s), "a@@aaaa") == 0);
		MyString_destroy(&s);
	}

	// ---------- insert(iterator, SOURCE_STR, int s_index, int count)
	// ----------
	{
		MyString s = MyString_create_cstr("aaaaa");
		MyString_iterator it = MyString_begin(&s);
		++it; // индекс 1
		MyString_insert_it_sub(&s, it, "abcde", 1, 2);
		printf("insert(iterator, \"abcde\", 1, 2) на индекс 1: \"%s\" "
			   "(ожидали \"abcaaaa\")\n",
			   MyString_c_str(&s));
		print_result("insert(iterator, SOURCE_STR, s_index, count)",
					 strcmp(MyString_c_str(&s), "abcaaaa") == 0);
		MyString_destroy(&s);
	}

	printf("\n=== ТЕСТЫ replace(iterator, ...) ===\n");

	// ---------- replace(iterator, count, SOURCE_STR) ----------
	{
		MyString s = MyString_create_cstr("hello amazing world");
		MyString_iterator it = MyString_begin(&s);
		for (int i = 0; i < 6; ++i)
			++it; // индекс 6

		MyString_replace_it(&s, it, 7, "wonderful");
		printf("replace(iterator@6, 7, \"wonderful\"): \"%s\" (ожидали "
			   "\"hello wonderful world\")\n",
			   MyString_c_str(&s));
		print_result("replace(iterator, count, SOURCE_STR)",
					 strcmp(MyString_c_str(&s), "hello wonderful world") == 0);
		MyString_destroy(&s);
	}

	// ---------- replace(iterator, count, SOURCE_STR, s_count) ----------
	{
		MyString s = MyString_create_cstr("hello amazing world");
		MyString_iterator it = MyString_begin(&s);
		for (int i = 0; i < 6; ++i)
			++it;

		MyString_replace_it_count(&s, it, 7,
								  "wonderful", 6);
		printf("replace(iterator@6, 7, \"wonderful\", 6): \"%s\" (ожидали "
			   "\"hello wonder world\")\n",
			   MyString_c_str(&s));
		print_result("replace(iterator, count, SOURCE_STR, s_count)",
					 strcmp(MyString_c_str(&s), "hello wonder world") == 0);
		MyString_destroy(&s);
	}

	// ---------- replace(iterator, count, SOURCE_STR, s_index, s_count)
	// ----------
	{
		MyString s = MyString_create_cstr("hello amazing world");
		MyString_iterator it = MyString_begin(&s);
		for (int i = 0; i < 6; ++i)
			++it;

		MyString_replace_it_sub(&s, it, 7,
								"wonderful", 1, 2);
		printf("replace(iterator@6, 7, \"wonderful\", 1, 2): \"%s\" "
			   "(ожидали \"hello on world\")\n",
			   MyString_c_str(&s));
		print_result("replace(iterator, count, SOURCE_STR, s_index, s_count)",
					 strcmp(MyString_c_str(&s), "hello on world") == 0);
		MyString_destroy(&s);
	}

	printf("\n=== ТЕСТЫ substr(const_iterator, count) ===\n");
	{
		MyString s = MyString_create_cstr("hello amazing world");
		MyString_const_iterator it = MyString_cbegin(&s);
		for (int i = 0; i < 6; ++i)
			++it; // индекс 6

		MyString sub = MyString_substr_it_count(&s, it, 7);
		printf("substr(const_iterator@6, 7): \"%s\" (ожидали \"amazing\")\n",
			   MyString_c_str(&sub));
		print_result("substr(const_iterator, count)",
					 strcmp(MyString_c_str(&sub), "amazing") == 0);
		MyString_destroy(&sub);
		MyString_destroy(&s);
	}

	printf("\n=== ТЕСТЫ самоприсваивания ===\n");

	// ---------- operator=(const char*) при самоприсваивании ----------
	{
		MyString s = MyString_create_cstr("self-assign test");
		MyString_assign_cstr(&s, MyString_c_str(&s));
		printf("self-assign через c_str(): \"%s\" (ожидали \"self-assign "
			   "test\")\n",
			   MyString_c_str(&s));
		print_result("operator=(const char*) self-assignment",
					 strcmp(MyString_c_str(&s), "self-assign test") == 0);
		MyString_destroy(&s);
	}

	// ---------- operator=(const MyString&) при самоприсваивании ----------
	{
		MyString s = MyString_create_cstr("self-assign myself");
		MyString_assign_copy(&s, &s);
		printf("self-assign через operator=(const MyString&): \"%s\" "
			   "(ожидали \"self-assign myself\")\n",
			   MyString_c_str(&s));
		print_result("operator=(const MyString&) self-assignment",
					 strcmp(MyString_c_str(&s), "self-assign myself") == 0);
		MyString_destroy(&s);
	}

	printf("\n=== ТЕСТЫ ЗАВЕРШЕНЫ ===\n");

	MyString_destroy(&str_t1);
	MyString_destroy(&str_t2);
	MyString_destroy(&str);
	MyString_destroy(&str2);
	MyString_destroy(&str3);
	MyString_destroy(&s_str1);
	MyString_destroy(&str4);
	MyString_destroy(&str5);
	MyString_destroy(&str6);
	MyString_destroy(&str7);
	MyString_destroy(&str8);
	MyString_destroy(&str_clear);
	MyString_destroy(&str_shrink);
	MyString_destroy(&str_eq);
	MyString_destroy(&str_eq_tmp);
	MyString_destroy(&str_eq_char);
	MyString_destroy(&str_cstr);
	MyString_destroy(&str_insert);
	MyString_destroy(&tmp);
	MyString_destroy(&str_append);
	MyString_destroy(&str_repl);
	MyString_destroy(&str_sub);
	MyString_destroy(&substr);
	MyString_destroy(&left);
	MyString_destroy(&right);
	MyString_destroy(&r);
	MyString_destroy(&str_brac);
	MyString_destroy(&a);
	MyString_destroy(&b);
	MyString_destroy(&str_find);
	MyString_destroy(&str_num);
	MyString_destroy(&str_float);
	MyString_destroy(&str_tofloat);
	MyString_destroy(&str_toint);

	return 0;
}
