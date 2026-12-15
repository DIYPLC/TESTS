/*
 * sleep_ns.c — реализация sleep_ns().
 *
 * Обёртка над системным вызовом nanosleep(); аналог time.sleep()
 * из Python: приостанавливает вызывающий поток на заданное время
 * и «досыпает» до конца, переживая прерывания сигналами (EINTR).
 *
 * Замечания:
 *   - Пауза переводит длительность из наносекунд в struct timespec
 *     (tv_sec + tv_nsec), как требуется nanosleep().
 *   - Второй аргумент nanosleep (rem) возвращает недоспанный остаток
 *     при прерывании; используем его, чтобы продолжить сон. Когда
 *     прерывания нет, nanosleep завершается сам — полное время ждём
 *     до конца, как time.sleep().
 *
 * Лицензия: GNU GPL v2 или более поздняя версия.
   */

#define _POSIX_C_SOURCE 199309L /* nanosleep                            */

#include "sleep_ns.h"    /* int sleep_ns (uint64_t)                    */
#include <errno.h>       /* errno, EINTR                               */
#include <time.h>        /* struct timespec, nanosleep                 */

/* Множитель: число наносекунд в одной секунде (10^9). */
#define NSEC_PER_SEC UINT64_C(1000000000)

int
sleep_ns (uint64_t nanoseconds)
{
  struct timespec req;   /* запрос паузы для nanosleep                 */
  struct timespec rem;   /* недоспанный остаток после прерывания       */
  uint64_t seconds;      /* целое число секунд                         */
  uint64_t nsec;         /* остаток наносекунд после деления на секунду */

  /* Разбиваем длительность на секунды и наносекунды, как того требует
   * структура struct timespec. */
  seconds = nanoseconds / NSEC_PER_SEC;
  nsec    = nanoseconds % NSEC_PER_SEC;

  req.tv_sec  = (time_t) seconds;
  req.tv_nsec = (long) nsec;

  /* Если приходит сигнал, nanosleep возвращается до конца интервала
   * с -1 и errno == EINTR, а в rem кладёт недоспанное время.
   * В этом случае переносим остаток в req и продолжаем спать — так
   * ведёт себя time.sleep() в Python. */
  while (nanosleep (&req, &rem) == -1)
    {
      if (errno != EINTR)
        return -1;   /* настоящая ошибка: возвращаем сигнал об отказе */

      req = rem;     /* дорассчитываем и продолжаем прерванный сон   */
    }

  return 0;
}