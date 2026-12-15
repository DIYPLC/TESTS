/*
 * main.c — точка входа с примером использования monotonic_ns().
 *
 * Сборка из трёх файлов: main.c, monotonic_ns.c, monotonic_ns.h.
 *
 * Пример компиляции и вызова из командной строки:
 *
 *   gcc -std=c11 -Wall -Wextra -O2 -o monotonic_ns main.c monotonic_ns.c
 *   ./monotonic_ns
 *
 * Командная строка, оптимизированная для отладки (без оптимизаций,
 * с включёнными предупреждениями и отладочными символами):
 *
 *   gcc -std=c11 -g3 -O0 -Wall -Wextra -pedantic -o monotonic_ns \
 *       main.c monotonic_ns.c
 *   gdb ./monotonic_ns          (запуск отладчика)
 *   valgrind ./monotonic_ns     (проверка утечек и ошибок памяти)
 *
 * Лицензия: GNU GPL v2 или более поздняя версия.
   */

#define _POSIX_C_SOURCE 199309L /* nanosleep                            */

#include <stdint.h>        /* int64_t                                   */
#include <time.h>          /* struct timespec, nanosleep                */
#include <stdio.h>         /* printf                                    */
#include "monotonic_ns.h"  /* int64_t monotonic_ns (void)               */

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