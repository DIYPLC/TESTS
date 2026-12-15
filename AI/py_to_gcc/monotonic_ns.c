/*
 * monotonic_ns.c — аналог функции time.monotonic_ns() из Python на чистом C.
 *
 * Функция возвращает целое число наносекунд, прошедших с некоего
 * произвольного момента времени (эпохи монотонных часов). Значение не
 * зависит от изменений системного времени, поэтому подходит для
 * измерения интервалов, разности времени и для таймингов.
 *
 * Требования:
 *   - Операционная система: Debian GNU/Linux (POSIX).
 *   - Компилятор: gcc (используется стандартная библиотека времени POSIX).
 *   - Возвращаемое значение: int64_t (до ~292 лет от эпохи часов, после
 *     чего наступает переполнение; на практике этого достаточно).
 *
 * Пример компиляции и вызова из командной строки:
 *
 *   gcc -std=c11 -Wall -Wextra -O2 -o monotonic_ns monotonic_ns.c
 *   ./monotonic_ns
 *
 * Командная строка, оптимизированная для отладки (без оптимизаций,
 * с включёнными предупреждениями и отладочными символами):
 *
 *   gcc -std=c11 -g3 -O0 -Wall -Wextra -pedantic -o monotonic_ns monotonic_ns.c
 *   gdb ./monotonic_ns          (запуск отладчика)
 *   valgrind ./monotonic_ns     (проверка утечек и ошибок памяти)
 *
 * Лицензия: GNU GPL v2 или более поздняя версия.
  */

#define _POSIX_C_SOURCE 199309L /* clock_gettime, CLOCK_MONOTONIC,     */
                                /* nanosleep                           */

#include <time.h>    /* struct timespec, clock_gettime, nanosleep      */
#include <stdint.h>  /* int64_t                                        */
#include <stdio.h>   /* printf                                         */

/* Множитель: число наносекунд в одной секунде (10^9). */
#define NSEC_PER_SEC INT64_C(1000000000)

/*
 * monotonic_ns — возвращает текущее показание монотонных часов
 * в наносекундах.
 *
 * Возвращает:
 *   int64_t — количество наносекунд с эпохи монотонных часов.
 *
 * Замечания:
 *   - Эпоха CLOCK_MONOTONIC не определена стандартом: это произвольная
 *     точка отсчёта (обычно момент загрузки системы). Использовать
 *     возвращаемое значение как абсолютное время нельзя — только для
 *     вычисления разностей (delta).
 *   - В отличие от Python, который возвращает произвольной точности int,
 *     здесь возвращается int64_t. При типичных нагрузках переполнение
 *     не достигается; при необходимости можно использовать __int128.
 */
int64_t
monotonic_ns (void)
{
  struct timespec ts;   /* Результат вызова clock_gettime.        */
  int64_t seconds;      /* Целое число секунд с эпохи часов.      */
  int64_t nanoseconds;  /* Дробная часть (наносекунды) из ts.tv_nsec. */

  /* CLOCK_MONOTONIC гарантированно возвращает успех на Debian/POSIX. */
  (void) clock_gettime (CLOCK_MONOTONIC, &ts);

  /* Переводим секунды в наносекунды и добавляем дробную часть. */
  seconds = (int64_t) ts.tv_sec;
  nanoseconds = seconds * NSEC_PER_SEC;
  nanoseconds += (int64_t) ts.tv_nsec;

  return nanoseconds;
}

/*
 * demo_usage — пример использования monotonic_ns(): измеряет время
 * выполнения фрагмента кода.
 *
 * печатает интервал в наносекундах и в секундах.
 */
static void
demo_usage (void)
{
  struct timespec req;  /* запрос паузы для nanosleep              */
  int64_t t0, t1;       /* показания часов до и после фрагмента     */

  t0 = monotonic_ns ();   /* начальное показание                    */

  /* Моделируем «полезную работу» паузой в 150 мс (150 000 000 нс),
   * чтобы интервал был заметно больше нуля. */
  req.tv_sec = 0;
  req.tv_nsec = 150000000L;
  (void) nanosleep (&req, NULL);

  t1 = monotonic_ns ();   /* показание после «работы»               */

  /* Интервал: разность показаний монотонных часов, наносекунды. */
  {
    int64_t delta = t1 - t0;

    printf ("start  = %lld нс\n", (long long)t0);
    printf ("stop   = %lld нс\n", (long long)t1);
    printf ("delta  = %lld нс\n", (long long)delta);
    printf ("delta  = %g с\n", (double)delta / 1.0e9);
  }
}

/* Точка входа: вызывает monotonic_ns() и показывает типовое применение. */
int
main (void)
{
  printf ("монотонные часы, наносекунды:\n");
  demo_usage ();
  return 0;
}