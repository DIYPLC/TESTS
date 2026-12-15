/*
 * sleep_ns.c — реализация sleep_ns().
 *
 * Обёртка над системным вызовом nanosleep(); аналог time.sleep()
 * из Python по смыслу: приостанавливает вызывающий поток на время.
 *
 * Замечания:
 *   - В отличие от time.sleep(), здесь нет дообработки прерывания
 *     сигналом (EINTR): при сигнале вызов вернётся досрочно.
 *   - Пауза переводит длительность из наносекунд в struct timespec
 *     (tv_sec + tv_nsec), как требуется nanosleep().
 *
 * Лицензия: GNU GPL v2 или более поздняя версия.
   */

#define _POSIX_C_SOURCE 199309L /* nanosleep                            */

#include "sleep_ns.h"    /* int sleep_ns (uint64_t)                    */
#include <time.h>        /* struct timespec, nanosleep                 */

/* Множитель: число наносекунд в одной секунде (10^9). */
#define NSEC_PER_SEC UINT64_C(1000000000)

int
sleep_ns (uint64_t nanoseconds)
{
  struct timespec req;   /* запрос паузы для nanosleep                 */
  uint64_t seconds;      /* целое число секунд                         */
  uint64_t nsec;         /* остаток наносекунд после деления на секунду */

  /* Разбиваем длительность на секунды и наносекунды, как того требует
   * структура struct timespec. */
  seconds = nanoseconds / NSEC_PER_SEC;
  nsec    = nanoseconds % NSEC_PER_SEC;

  req.tv_sec  = (time_t) seconds;
  req.tv_nsec = (long) nsec;

  /* nanosleep возвращает 0 при полной паузе и -1 при прерывании
   * сигналом. Возвращаем результат как есть. */
  return nanosleep (&req, NULL);
}