/*
 * main.c — точка входа с примером использования monotonic_ns().
 *
 * Сборка из четырёх файлов: main.c, sleep_ns.c, monotonic_ns.c и
 * заголовков sleep_ns.h, monotonic_ns.h.
 *
 * Пример компиляции и вызова из командной строки:
 *
 *   gcc -std=c11 -Wall -Wextra -O2 -o monotonic_ns \
 *       main.c sleep_ns.c monotonic_ns.c
 *   ./monotonic_ns
 *
 * Командная строка, оптимизированная для отладки (без оптимизаций,
 * с включёнными предупреждениями и отладочными символами):
 *
 *   gcc -std=c11 -g3 -O0 -Wall -Wextra -pedantic -o monotonic_ns \
 *       main.c sleep_ns.c monotonic_ns.c
 *   gdb ./monotonic_ns          (запуск отладчика)
 *   valgrind ./monotonic_ns     (проверка утечек и ошибок памяти)
 *
 * Лицензия: GNU GPL v2 или более поздняя версия.
   */

#include <stdint.h>        /* int64_t                                   */
#include <stdio.h>         /* printf                                    */
#include "sleep_ns.h"      /* int sleep_ns (uint64_t)                   */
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
  int64_t t0, t1;       /* показания часов до и после фрагмента     */

  t0 = monotonic_ns ();   /* начальное показание                    */

  /* Моделируем «полезную работу» паузой в 150 мс (150 000 000 нс),
   * чтобы интервал был заметно больше нуля. */
  (void) sleep_ns (150000000ULL);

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