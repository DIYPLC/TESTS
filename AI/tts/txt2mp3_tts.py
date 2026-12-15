#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
txt2mp3-tts — графическая программа преобразования текстового файла
в речь (Text-To-Speech, TTS) с сохранением результата в MP3.

============================================================================
ПРОМТ (исходное задание, под которое написана программа)
============================================================================

***
Проверь на орфографические ошибки текст ниже:
***
Напиши программу для преобразования текстового файла txt в речь (TTS).
Для озвучки по умолчанию используй женский русский голос.
Добавь в программу возможность выбора различных голосов и детальные настройки голоса.
Каждое предложение озвучивай в отдельный файл, а потом склей все файлы в один финальный файл mp3.
При склейке промежуточных аудио файлов не должно быть искажений звука.
Финальный озвученный текст запиши в одноименный файл формата mp3.
***
Программа должна запускаться на linux debian.
Аппаратная платформа amd64.
Программу написать на языке python3.
Использовать графический интерфейс на базе tkinter.
Программа после установки должна работать оффлайн.
Добавь возможность запуска программы из командной строки для запуска на сервере без графического интерфейса.
Опиши пример использования из командной строки в комментариях к программе.
При установке библиотек python учти требования PEP 668.
Библиотеки для python необходимо скачать в папку pypi_offline, которая должна лежать в одной папке с исполняемым файлом на python.
Если необходимо заранее скачать какие-либо библиотеки или программы, то при первом запуске программы они должны сами скачаться и установиться.
После перезагрузки компьютера скачанные библиотеки и программы не должны удаляться.
***
Сделай внутри программы текстовый журнал куда печатай все команды которые выполняются по ходу выполнения программы.
При скачивании дополнительных библиотек и программ нужно явным образом печатать их название в журнал.
Все сообщения которые пишутся в журнал также должны дублироваться в консоль функцией print().
***
Отформатируй исходный код программы согласно стилю кодирования PEP 8.
В комментарии добавь использование лицензии gnu gpl 2+.
Добавь в код программы комментарии на русском языке.
Комментарии должны описывать назначение отдельных функций, классов, модулей.
В начале файла должно быть описание архитектуры программы.
В начале файла должно быть описано как функции классы и модули взаимодействуют между собой.
В начале файла должны быть описаны паттерны программирования где и как они использовались (если использовались).
В комментарии добавь использование лицензии gnu gpl 2+.
В начале файла вставь prompt, описанный выше.
***
Использовать DeepSeek V4 Flash medium
TODO backend frontend cross platform windows/linux
TODO разделение на backend и frontend
TODO портировать windows
TODO портировать на c++ Qt
***

============================================================================
АРХИТЕКТУРА ПРОГРАММЫ
============================================================================
Программа построена по принципу многослойной архитектуры (layered
architecture), в которой прикладная логика отделена от пользовательского
интерфейса и от внешних инструментов. Ниже перечислены слои.

  1. Слой зависимостей — класс DependencyManager.
     Отвечает за самодостаточность программы при работе оффлайн:
       а) проверяет наличие системы pip (ensurepip) у системного
          интерпретатора Python;
       б) устанавливает пакет «piper-tts» в локальную папку
          «pypi_offline», которая лежит рядом с исполняемым файлом
          (.py или упакованным приложением);
       в) загружает голосовые модели Piper в подпапку «voices».
     Папка «pypi_offline» записана на диск и потому переживает
     перезагрузку компьютера. Установка выполняется через pip с
     параметром --target, что не затрагивает системное окружение
     Python и тем самым обходит ограничения PEP 668.

  2. Слой ядра (TTS-движок) — класс TTSProcessor.
     Читает текст, делит его на предложения, озвучивает каждое
     предложение отдельным аудиофайлом (WAV без потерь) через
     движок "piper_tts", а затем склеивает эти промежуточные файлы
     в один финальный MP3. Чтобы при склейке не возникало искажений,
     промежуточные предложения хранятся в несжатом формате WAV, а
     итоговое MP3 пишется за один проход перекодирования ffmpeg.

  3. Слой звука — класс AudioTools.
     Тонкая обёртка над ffmpeg: склейка и проверка аудио. Гарантирует,
     что конкатенация выполняется без потери качества (составной
     поток из несжатых WAV перекодируется в MP3 один раз).

  4. Слой голосов — класс VoiceManager.
     Хранит описание доступных голосов (язык, имя, качество, пол) и
     предоставляет API для выбора голоса и применения детальных
     настроек синтеза (скорость, шум, громкость, паузы).

  5. Слой логики приложения — класс TTSApplication.
     Координатор: связывает голоса, настройки и движок, ведёт
     историю прогресса и передаёт колбэки в интерфейс
     (паттерн «Наблюдатель»).

  6. Слой интерфейса — класс App (tkinter).
     Графический интерфейс: выбор входного .txt, выбор голоса,
     детальные настройки голоса, кнопки запуска, индикатор прогресса
     и журнал операций. Не содержит логики, только отображает
     состояние приложения и вызывает его методы.

Поток данных на высоком уровне:
  App --(выбор параметров)--> TTSApplication --> VoiceManager
                                     |
                                     v
                               TTSProcessor --> AudioTools --> piper_tts / ffmpeg
                                     |                     |
                                     v                     v
                            промежуточные WAV  -->  итоговый MP3

Информация о прогрессе поднимается в обратном направлении через
колбэки (callbacks) и интерфейс Queue tkinter, а не через прямое
обращение GUI к потокам обработки (см. раздел «Паттерны»).

============================================================================
ВЗАИМОДЕЙСТВИЕ ФУНКЦИЙ, КЛАССОВ И МОДУЛЕЙ
============================================================================
Используемые стандартные модули:
  - os, sys, shutil, subprocess, pathlib  — работа с файловой системой,
    процессами и путями;
  - tkinter, filedialog, messagebox, ttk  — графический интерфейс;
  - threading, queue  — запуск длительной озвучки в отдельном потоке и
    безопасная передача сообщений о прогрессе в поток GUI;
  - urllib.request, json  — загрузка списка голосов и моделей (Piper);
  - re  — разбор текста на предложения.

Главные классы и их связи:
  - DependencyManager.ensure_environment(callback):
        Получает/устанавливает piper-tts в pypi_offline и голос.
  - VoiceManager.load() / VoiceManager.to_arguments(...):
        Возвращает список голосов и словарь аргументов для piper_tts.
  - AudioTools.concatenate_chunks(...) / probe(...):
        Выполняют склейку аудио и проверку результата.
  - TTSProcessor.process_text(text, voice, options, progress_cb):
        Организует полный цикл озвучки; возвращает путь к MP3.
  - TTSApplication.run_synthesis(...):
        Запускает процесс снабжённого настройками текста.
  - App.start_button_callback() / App._worker(...):
        Привязывают GUI к TTSApplication в фоновом потоке.

Порядок вызова при реальном запуске:
  App.__init__ -> DependencyManager.ensure_environment (первый раз)
               -> VoiceManager.load
               -> TTSApplication
  [нажатие «Озвучить»]
  App._worker (поток) -> TTSApplication.run_synthesis
                          -> TTSProcessor.process_text
                              -> AudioTools.concatenate_chunks
  TTSApplication -> колбэк прогресса -> Queue -> снова в GUI-поток
  -> App._poll_queue обновляет прогресс-бар.

============================================================================
ЗАПУСК ИЗ КОМАНДНОЙ СТРОКИ (CLI, для сервера без графического интерфейса)
============================================================================
Программа поддерживает два режима:
  1. Графический (по умолчанию): запуск без аргументов открывает окно
     tkinter.
  2. Командная строка (CLI): запуск на сервере или в скрипте без
     дисплея. В этом режиме параметры передаются через аргументы
     командной строки (см. argparse ниже). Импорт tkinter в CLI-режиме
     не выполняется, поэтому модуль работает и там, где библиотека
     python3-tk не установлена.

Пример использования из командной строки:

  # Озвучить файл голосом по умолчанию (женский русский ru_RU-irina-medium).
  # Результат — файл "текст.mp3" рядом с исходным "текст.txt".
  python3 txt2mp3_tts.py --cli текст.txt

  # Выбрать конкретный голос.
  python3 txt2mp3_tts.py --cli текст.txt --voice ru_RU-denis-medium

  # Изменить скорость (0.5 — медленнее, 2.0 — быстрее).
  python3 txt2mp3_tts.py --cli текст.txt --length-scale 0.9

  # Настроить шум, громкость и паузу между предложениями.
  python3 txt2mp3_tts.py --cli текст.txt --noise-scale 0.5 \
      --noise-w-scale 0.6 --volume 1.2 --sentence-silence 0.3

  # Указать имя выходного файла (по умолчанию — как у входного).
  python3 txt2mp3_tts.py --cli текст.txt --output озвучка.mp3

  # Показать список доступных голосов (--list-voices).
  python3 txt2mp3_tts.py --cli --list-voices

При запуске без аргументов (без --cli) открывается графический
интерфейс. Для справки по всем параметрам выполните:
  python3 txt2mp3_tts.py --help

============================================================================
ПАТТЕРНЫ ПРОГРАММИРОВАНИЯ
============================================================================
1. Фасад (Facade) — класс DependencyManager.
   Скрывает сложность установки движка, загрузки голосов и настройки
   окружения за одним простым методом ensure_environment().

2. Стратегия (Strategy) — выбор голоса и параметров синтеза.
   Набор параметров (length_scale, noise_scale, noise_w_scale, volume,
   sentence_silence) инкапсулирован в VoiceManager. Разные «стратегии»
   озвучки (женский голос по умолчанию, мужской голос, изменённая
   скорость и т. д.) реализуются одним интерфейсом to_arguments().

3. Наблюдатель (Observer) — прогресс выполнения.
   TTSProcessor не знает об интерфейсе: он лишь вызывает функцию-
   колбэк progress_cb(percent, message). GUI подписывается на этот
   колбэк, превращая его в сообщение очереди Queue для безопасного
   обновления графика.

4. Абстрактная фабрика команд (Factory Method) — AudioTools.
   Методы, порождающие готовые списки аргументов для subprocess
   (команды ffmpeg для склейки, проверки, конвертации).

5. Шаблонный метод (Template Method) — процесс озвучки.
   TTSProcessor.process определяет фиксированную последовательность
   шагов (разбить -> синтезировать -> склеить), а конкретная
   реализация этих шагов вынесена в отдельные методы.

============================================================================
ТЕКСТОВЫЙ ЖУРНАЛ КОМАНД
============================================================================
Внутри программы ведётся текстовый журнал операций (глобальный объект
CommandLogger с именем LOG). В него записываются:

  - каждая выполняемая команда (pip install, python -m piper_tts,
    ffmpeg, ffprobe, apt-get и т.д.) — строка начинается с префикса «$»;
  - факты скачивания библиотек и программ с их явными названиями
    (сообщение уровня «dl»: «[загрузка] Скачиваю: …»);
  - этапы хода выполнения озвучки.

Журнал выводится следующими способами:
  - в графическом интерфейсе — в текстовое поле «Журнал» (App);
  - в командном режиме (--cli) — в стандартный вывод;
  - каждая запись журнала всегда дополнительно дублируется в консоль
    через print() внутри CommandLogger._emit (требование задания).

Единая точка запуска команд — функция run_command(), которая
перед вызовом subprocess заносит команду в журнал. Это
гарантирует, что ни одна команда не останется незаписанной.

============================================================================
ЛИЦЕНЗИЯ
============================================================================
    txt2mp3-tts — программа преобразования TXT в речь (TTS) с GUI.
    Copyright (C) 2026

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
    See the GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program; if not, write to the Free Software
    Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston,
    MA 02110-1301 USA.

============================================================================
"""

from __future__ import annotations

import argparse
import json
import os
import queue
import re
import shutil
import subprocess
import sys
import threading
import urllib.request
from pathlib import Path

# Модуль tkinter (графический интерфейс) импортируется лениво, внутри
# функций. Это позволяет программе работать в режиме командной строки
# (--cli) на сервере, где пакет python3-tk может быть не установлен.
# Назначение переменных-псевдонимов происходит при первом обращении к GUI.
tk = None
ttk = None
filedialog = None
messagebox = None


def _import_tkinter() -> None:
    """Лениво импортирует tkinter и его подмодули.

    Используется перед созданием графического интерфейса. Если tkinter
    недоступен, возбуждается ImportError с понятным сообщением.
    """
    global tk, ttk, filedialog, messagebox
    import tkinter as _tk
    from tkinter import filedialog as _filedialog
    from tkinter import messagebox as _messagebox
    from tkinter import ttk as _ttk

    tk = _tk
    ttk = _ttk
    filedialog = _filedialog
    messagebox = _messagebox


class CommandLogger:
    """Журнал операций программы (паттерн «Наблюдатель»).

    Фиксирует все выполняемые командой команды и важные события
    (загрузку библиотек, скачивание голосов, синтез и склейку).
    Подписчики (графический интерфейс, командная строка) передают
    функции-колбэки, которые вызываются для каждой записи журнала.

    Уровни записи:
      «cmd»    — команда, которая выполняется (subprocess);
      «info»   — обычное сообщение о ходе, включая этапы;
      «dl»     — сообщение о скачивании библиотеки/голоса.
    """

    def __init__(self, echo_to_console=True):
        """Инициализирует журнал.

        :param echo_to_console: если True, каждая запись дополнительно
            выводится в консоль через print(). Это требование задания:
            все сообщения журнала дублируются в консоль.
        """
        self._subscribers = []
        self._echo_to_console = echo_to_console

    # --------------------------------------------------------------
    def subscribe(self, callback) -> None:
        """Подписывает колбэк(запись) на события журнала."""
        if callback not in self._subscribers:
            self._subscribers.append(callback)

    # --------------------------------------------------------------
    def _format(self, level: str, message: str) -> str:
        """Форматирует запись журнала для вывода в консоль."""
        if level == "cmd":
            return "$ %s" % message
        if level == "dl":
            return "[загрузка] Скачиваю: %s" % message
        return " - %s" % message

    # --------------------------------------------------------------
    def _emit(self, level: str, message: str) -> None:
        """Рассматривает запись журнала всем подписчикам.

        Каждая запись также дублируется в консоль через print().
        Это обеспечивает единообразное поведение в GUI и в CLI.
        """
        if self._echo_to_console:
            print(self._format(level, message))
        for cb in self._subscribers:
            try:
                cb(level, message)
            except Exception:
                pass                              # сбой подписчика не критичен

    def cmd(self, command) -> None:
        """Пишет в журнал команду, которая будет выполнена."""
        text = command if isinstance(command, str) else " ".join(str(x) for x in command)
        self._emit("cmd", text)

    def info(self, message: str) -> None:
        """Пишет в журнал обычное сообщение."""
        self._emit("info", message)

    def download(self, what: str) -> None:
        """Пишет в журнал факт скачивания библиотеки/голоса.

        Требование задания: при скачивании библиотек/программ явно
        печатать их название в журнал.
        """
        self._emit("dl", "%s" % what)


#: Единый журнал операций, доступный всем модулям программы.
LOG = CommandLogger()


def run_command(command, _log_msg=None, **kwargs):
    """Выполняет команду subprocess и пишет её в журнал.

    Это единая точка запуска всех внешних команд (pip, ffmpeg, piper,
    apt-get). Поле `_log_msg` (необязательное) задаёт своё сообщение;
    по умолчанию в журнал попадает полная командная строка.

    :param command: список аргументов команды.
    :param _log_msg: альтернативный текст для журнала (или None).
    :param kwargs: параметры, передаваемые в subprocess.run.
    :return: объект CompletedProcess от subprocess.
    """
    LOG.cmd(_log_msg if _log_msg is not None else command)
    return subprocess.run(command, **kwargs)


# ---------------------------------------------------------------------------
# Константы приложения
# ---------------------------------------------------------------------------

#: Имя приложения (используется для каталогов и заголовков окон).
APP_NAME = "txt2mp3-tts"

#: URL источника списка голосов Piper (Hugging Face).
VOICES_JSON_URL = (
    "https://huggingface.co/rhasspy/piper-voices/resolve/main/voices.json"
    "?download=true"
)

#: Шаблон URL для скачивания конкретной модели голоса.
VOICE_URL_FORMAT = (
    "https://huggingface.co/rhasspy/piper-voices/resolve/main/"
    "{lang_family}/{lang_code}/{voice_name}/{voice_quality}/"
    "{lang_code}-{voice_name}-{voice_quality}{extension}?download=true"
)

#: Имя пакета Python, используемого как движок синтеза речи.
PIPER_PACKAGE = "piper-tts"

#: Женский русский голос, используемый по умолчанию.
DEFAULT_VOICE = "ru_RU-irina-medium"

#: Расширения файлов моделей голоса.
MODEL_EXTENSIONS = (".onnx", ".onnx.json")


def app_dir() -> Path:
    """Возвращает каталог, в котором лежит исполняемый файл.

    Если программа запущена как сценарий (.py), возвращается каталог
    скрипта. Если она упакована (например, в PyInstaller), используется
    каталог исполняемого файла sys._MEIPASS. В эту папку кладётся
    каталог pypi_offline, поэтому библиотеки пережидают перезагрузку.
    """
    if getattr(sys, "frozen", False):           # работа в PyInstaller
        return Path(sys.executable).parent.resolve()
    return Path(__file__).resolve().parent


def offline_dir() -> Path:
    """Возвращает путь к папке pypi_offline (рядом с программой)."""
    return app_dir() / "pypi_offline"


def data_dir() -> Path:
    """Возвращает каталог данных приложения (голоса).

    Каталог занимается в папке программы, чтобы голоса тоже не удалялись
    при перезагрузке и работали оффлайн.
    """
    directory = app_dir() / "data"
    directory.mkdir(parents=True, exist_ok=True)
    return directory


class DependencyManager:
    """Фасад управления внешними зависимостями.

    Занимается тремя задачами:
      1. Создаёт папку pypi_offline (рядом с программой).
      2. Устанавливает pip-пакет piper-tts в эту папку, используя
         `pip install --target` (это обходит ограничения PEP 668,
         так как системное окружение Python не затрагивается).
      3. Загружает голосовую модель Piper (по умолчанию женского
         русского голоса) в каталог данных приложения.
    Плюс проверка наличия внешней утилиты ffmpeg.

    При первом запуске программа сама скачивает и устанавливает все
    необходимые компоненты и печатает их имена (требование задания).
    Папка pypi_offline сохраняется на диске и после перезагрузки
    компьютера не удаляется, благодаря чему программа работает оффлайн.
    """

    def __init__(self):
        """Инициализирует менеджер зависимостей."""
        self.base_dir = app_dir()
        self.offline = offline_dir()
        self.voices_dir = data_dir() / "voices"
        self.voices_dir.mkdir(parents=True, exist_ok=True)

    # ------------------------------------------------------------------
    def ensure_pypi(self, progress_cb) -> bool:
        """Устанавливает piper-tts в pypi_offline, если ещё не установлен.

        Проверяет наличие модуля piper_tts в папке pypi_offline (через
        PYTHONPATH). Если модуля нет — устанавливает пакет командой
        `pip install --target`. Имя устанавливаемого пакета явно
        передаётся в progress_cb. Работает как первичная установка, так
        и повторная (после перезагрузки): повторно ничего не качает.
        """
        if self.is_pypi_ready():
            progress_cb("Библиотеки уже установлены в pypi_offline")
            return True

        progress_cb("Подготавливаю каталог pypi_offline…")
        self.offline.mkdir(parents=True, exist_ok=True)

        # Убеждаемся, что pip доступен у системного интерпретатора.
        try:
            run_command(
                [sys.executable, "-m", "ensurepip", "--upgrade"],
                check=False, capture_output=True,
            )
        except Exception:                       # безобидно
            pass

        progress_cb("Устанавливаю пакет: %s" % PIPER_PACKAGE)
        LOG.download(PIPER_PACKAGE)             # явно печатаем название пакета
        cmd = [
            sys.executable, "-m", "pip", "install",
            "--target", str(self.offline),
            PIPER_PACKAGE,
        ]
        try:
            result = run_command(
                cmd, capture_output=True, timeout=900,
            )
        except Exception as exc:
            progress_cb("Не удалось выполнить pip: %r" % exc)
            return False
        if result.returncode != 0:
            err = result.stderr.decode("utf-8", "replace")
            progress_cb("pip завершился с ошибкой:\n%s" % err)
            return False
        if not self.is_pypi_ready():
            progress_cb("Пакет установлен, но модуль не найден")
            return False
        return True

    # ------------------------------------------------------------------
    def is_pypi_ready(self) -> bool:
        """Проверяет, что piper_tts доступен в pypi_offline.

        Подмешивает путь pypi_offline в PYTHONPATH и пробует импортировать
        модуль piper_tts во временном процессе. Это надёжнее, чем просто
        проверять наличие файлов, так как проверяется фактическая
        работоспособность модуля.
        """
        check_code = "import piper_tts; print('ok')"
        env = dict(os.environ)
        env["PYTHONPATH"] = str(self.offline) + os.pathsep + env.get("PYTHONPATH", "")
        try:
            result = run_command(
                [sys.executable, "-c", check_code],
                env=env, capture_output=True, timeout=60,
            )
            return result.returncode == 0 and b"ok" in result.stdout
        except Exception:
            return False

    # ------------------------------------------------------------------
    def piper_env(self) -> dict:
        """Возвращает окружение с PYTHONPATH на pypi_offline.

        Необходимо, чтобы `python -m piper_tts` находил библиотеки,
        помещённые в pypi_offline, даже если программа запускается из
        любого каталога.
        """
        env = dict(os.environ)
        env["PYTHONPATH"] = str(self.offline) + os.pathsep + env.get("PYTHONPATH", "")
        return env

    # ------------------------------------------------------------------
    def ensure_default_voice(self, progress_cb) -> bool:
        """Загружает голосовую модель по умолчанию, если её нет.

        Значения Имя голоса и путь к модели задаются в конфигурации.
        Скачивание выполняется функциями этого класса с явным выводом
        названия голоса в progress_cb.
        """
        model, config = self.voice_files(DEFAULT_VOICE)
        if model.exists() and config.exists():
            return True
        progress_cb("Загружаю голосовую модель: %s" % DEFAULT_VOICE)
        try:
            self.download_voice(DEFAULT_VOICE, self.voices_dir, progress_cb)
            return True
        except Exception as exc:
            progress_cb("Не удалось загрузить голос: %r" % exc)
            return False

    # ------------------------------------------------------------------
    def ensure_environment(self, progress_cb) -> bool:
        """Гарантирует готовность всех зависимостей.

        Сначала проверяет ffmpeg, затем питон-зависимости (pypi_offline),
        затем голос по умолчанию. Возвращает True, если всё готово.
        """
        self._check_ffmpeg(progress_cb)
        if not self.ensure_pypi(progress_cb):
            return False
        if not self.ensure_default_voice(progress_cb):
            return False
        return True

    # ------------------------------------------------------------------
    def _check_ffmpeg(self, progress_cb) -> None:
        """Проверяет доступность ffmpeg и сообщает о способе установки.

        ffmpeg нужно для склейки промежуточных файлов в MP3. Если он
        отсутствует, программа пытается установить его через apt-get.
        Поскольку установка системного пакета требует прав
        администратора, при сбое выводится понятное сообщение.
        """
        if shutil.which("ffmpeg"):
            return
        progress_cb("ffmpeg не найден — устанавливаю через apt-get...")
        LOG.download("ffmpeg")                  # явно печатаем название программы
        try:
            run_command(
                ["sudo", "apt-get", "update", "-y"],
                check=False, capture_output=True, timeout=600,
            )
            run_command(
                ["sudo", "apt-get", "install", "-y", "ffmpeg"],
                check=False, capture_output=True, timeout=900,
            )
        except Exception as exc:                # сужено в интерфейсе
            progress_cb("Не удалось установить ffmpeg: %r" % exc)
        if not shutil.which("ffmpeg"):
            raise RuntimeError(
                "ffmpeg не установлен. Запустите sudo apt-get install -y "
                "ffmpeg и повторите запуск программы."
            )

    # ------------------------------------------------------------------
    def voice_files(self, name: str):
        """Возвращает (модель, конфиг) для голоса с именем name."""
        model = self.voices_dir / (name + ".onnx")
        config = self.voices_dir / (name + ".onnx.json")
        return model, config

    # ------------------------------------------------------------------
    def download_voice(self, name, voices_dir: Path, progress_cb) -> None:
        """Скачивает модель голоса Piper по имени.

        Парсит имя голоса вида "ru_RU-irina-medium" на составляющие и
        формирует URL вида https://huggingface.co/... Файлы модели
        записываются только после полной загрузки во временный файл,
        чтобы не повредить существующие модели.
        """
        match = re.match(
            r"^(?P<lang_family>[^-]+)_(?P<lang_region>[^-]+)-"
            r"(?P<voice_name>[^-]+)-(?P<voice_quality>.+)$",
            name,
        )
        if not match:
            raise ValueError("Некорректное имя голоса: %s" % name)
        LOG.download(name)                      # явно печатаем имя голоса
        lang_family = match.group("lang_family")
        lang_code = lang_family + "_" + match.group("lang_region")
        voice_name = match.group("voice_name")
        voice_quality = match.group("voice_quality")
        for extension in MODEL_EXTENSIONS:
            url = VOICE_URL_FORMAT.format(
                lang_family=lang_family,
                lang_code=lang_code,
                voice_name=voice_name,
                voice_quality=voice_quality,
                extension=extension,
            )
            dest = voices_dir / (name + extension)
            progress_cb("Загружаю %s …" % os.path.basename(dest))
            self._fetch(url, dest)

    # ------------------------------------------------------------------
    @staticmethod
    def _fetch(url: str, dest: Path) -> None:
        """Скачивает URL в файл dest (потоково, со временным файлом)."""
        tmp = dest.with_suffix(dest.suffix + ".part")
        with urllib.request.urlopen(url, timeout=120) as resp, open(tmp, "wb") as out:
            shutil.copyfileobj(resp, out)
        tmp.replace(dest)


class VoiceManager:
    """Стратегия голосов: хранит описания голосов и их настройки.

    Предоставляет:
      - load(): возвращает доступные голоса (из ручного набора русских
        голосов Piper, а также ранее скачанные модели);
      - to_arguments(...): преобразует голос и детальные настройки
        в набор аргументов для команды piper_tts.
    """

    #: Известные русские голоса Piper (женские и мужские).
    KNOWN_VOICES = [
        "ru_RU-irina-medium",   # женский
        "ru_RU-denis-medium",   # мужской
        "ru_RU-dmitri-medium",  # мужской
        "ru_RU-ruslan-medium",  # мужской
    ]

    def __init__(self, voices_dir: Path):
        """Инициализирует менеджер голосов."""
        self.voices_dir = voices_dir

    def load(self) -> list:
        """Возвращает список известных голосов приложения."""
        voices = list(self.KNOWN_VOICES)
        # Добавляем голоса, которые выкачивались ранее в каталог voices.
        if self.voices_dir.exists():
            for f in sorted(self.voices_dir.glob("*.onnx")):
                name = f.name[:-len(".onnx")]
                if name not in voices:
                    voices.append(name)
        return voices

    def is_downloaded(self, name: str) -> bool:
        """Проверяет, скачана ли модель голоса на диск."""
        model, config = (
            self.voices_dir / (name + ".onnx"),
            self.voices_dir / (name + ".onnx.json"),
        )
        return model.exists() and config.exists()

    def to_arguments(self, name: str,
                     length_scale=1.0, noise_scale=0.667,
                     noise_w_scale=0.8, volume=1.0,
                     sentence_silence=0.0) -> list:
        """Формирует аргументы командной строки для piper_tts.

        :param name: имя голоса, например ru_RU-irina-medium.
        :param length_scale: масштаб длительности (скорость речи).
        :param noise_scale: масштаб случайного шума генератора.
        :param noise_w_scale: масштаб «ширины» фонем.
        :param volume: множитель громкости.
        :param sentence_silence: пауза (в секундах) после предложений.
        :return: список аргументов для subprocess ([...]).
        """
        model, config = self.voice_files(name)
        args = ["-m", str(model), "-c", str(config)]
        args += ["--length-scale", str(length_scale)]
        args += ["--noise-scale", str(noise_scale)]
        args += ["--noise-w-scale", str(noise_w_scale)]
        args += ["--volume", str(volume)]
        if sentence_silence and sentence_silence > 0:
            args += ["--sentence-silence", str(sentence_silence)]
        return args

    def voice_files(self, name: str):
        """Возвращает (модель, конфиг) для голоса."""
        return (self.voices_dir / (name + ".onnx"),
                self.voices_dir / (name + ".onnx.json"))

    # ------------------------------------------------------------------
    @staticmethod
    def download_voice_by_name(name: str, base_dir: Path, progress_cb) -> None:
        """Скачивает голос, если он ещё не скачан."""
        mgr_generic = VoiceManager(data_dir() / "voices")
        if mgr_generic.is_downloaded(name):
            progress_cb("Голос %s уже загружен" % name)
            return
        DependencyManager().download_voice(
            name, mgr_generic.voices_dir, progress_cb)
        progress_cb("Голос %s загружен" % name)


class AudioTools:
    """Работает с аудиофайлами через ffmpeg (склейка, проверка).

    Инкапсулирует команды ffmpeg, гарантируя отсутствие искажений при
    объединении промежуточных файлов: промежуточные предложения
    хранятся в несжатом WAV (без потерь), а итоговый MP3 пишется один
    раз за один проход перекодирования.
    """

    @staticmethod
    def concatenate_chunks(chunks: list, output: Path) -> None:
        """Склеивает список WAV-файлов в один MP3.

        Использует concat-демаксер ffmpeg, который пристыковывает
        аудиопотоки без ресемплинга; затем один проход перекодирования
        превращает поток в MP3. Это исключает появление «щелчков» или
        наложений между фрагментами.
        """
        if not chunks:
            raise ValueError("Нет фрагментов для склейки")
        listfile = output.parent / (output.stem + ".ffconcat.txt")
        with open(listfile, "w", encoding="utf-8") as fh:
            for c in chunks:
                fh.write("file '%s'\n" % str(c).replace("'", "''"))
        cmd = [
            "ffmpeg", "-y", "-loglevel", "error",
            "-f", "concat", "-safe", "0",
            "-i", str(listfile),
            "-c:a", "libmp3lame", "-b:a", "192k", "-ar", "22050",
            str(output),
        ]
        run_command(cmd, check=True, capture_output=True)
        listfile.unlink(missing_ok=True)

    @staticmethod
    def probe(path: Path) -> dict:
        """Возвращает словарь с параметрами аудиофайла (ffprobe).

        Используется для проверки, что итоговый MP3 создан корректно.
        """
        cmd = [
            "ffprobe", "-v", "error",
            "-show_entries", "format=duration,size:stream=codec_name,sample_rate",
            "-of", "json", str(path),
        ]
        result = run_command(cmd, capture_output=True, check=True)
        return json.loads(result.stdout.decode())


class TTSProcessor:
    """Ядро синтеза: разбиение на предложения и вызов piper_tts.

    Полный цикл:
      1. Разделить исходный текст на предложения регулярным выражением.
      2. Для каждого предложения создать отдельный WAV-файл через
         python -m piper_tts с PYTHONPATH на pypi_offline.
      3. Склеить все WAV-файлы в один MP3 через AudioTools.
    """

    def __init__(self, deps: DependencyManager, voice_manager: VoiceManager):
        """Инициализирует процессор.

        :param deps: менеджер зависимостей (для окружения и пути).
        :param voice_manager: менеджер голосов для настроек.
        """
        self.deps = deps
        self.voice_manager = voice_manager

    # ------------------------------------------------------------------
    @staticmethod
    def split_sentences(text: str) -> list:
        """Делит текст на предложения по знакам препинания.

        Точки, восклицательные и вопросительные знаки, многоточие;
        границей считается знак, за которым следует пробел и буква
        (заглавная кириллица/латиница, кавычка). Пустые куски
        отбрасываются.
        """
        parts = re.split(r'(?<=[.!?…])\s+(?=[А-ЯЁA-Z«"(])', text)
        sentences = []
        for part in parts:
            part = part.strip()
            if part:
                sentences.append(part)
        return sentences

    # ------------------------------------------------------------------
    def process(self, text: str, voice_name: str, options: dict,
                workdir: Path, output: Path, progress_cb) -> Path:
        """Выполняет полный цикл озвучки текста.

        :param text: входной текст.
        :param voice_name: имя голоса.
        :param options: словарь детальных настроек (см. VoiceManager).
        :param workdir: каталог для промежуточных файлов.
        :param output: путь к итоговому файлу MP3.
        :param progress_cb: колбэк (percent, message).
        :return: путь к итоговому MP3.
        """
        sentences = self.split_sentences(text)
        if not sentences:
            raise ValueError("Не найдено предложений в тексте")
        workdir.mkdir(parents=True, exist_ok=True)
        total = len(sentences)
        progress_cb(0, "Разбито на %d предложений" % total)

        model, config = self.voice_manager.voice_files(voice_name)
        if not model.exists() or not config.exists():
            raise RuntimeError("Голос не загружен: %s" % voice_name)
        args_base = self.voice_manager.to_arguments(
            voice_name,
            length_scale=options.get("length_scale", 1.0),
            noise_scale=options.get("noise_scale", 0.667),
            noise_w_scale=options.get("noise_w_scale", 0.8),
            volume=options.get("volume", 1.0),
            sentence_silence=options.get("sentence_silence", 0.0),
        )

        chunks = []
        for i, sent in enumerate(sentences, start=1):
            wav = workdir / ("sent_%04d.wav" % i)
            self._synthesize_sentence(sent, args_base, wav)
            chunks.append(wav)
            progress_cb(int(i / total * 90), "Предложение %d/%d" % (i, total))

        progress_cb(92, "Склеиваю файлы в MP3...")
        AudioTools.concatenate_chunks(chunks, output)
        # Проверяем результат.
        AudioTools.probe(output)
        return output

    # ------------------------------------------------------------------
    def _synthesize_sentence(self, sentence: str, args_base: list, wav: Path) -> None:
        """Синтезирует одно предложение в WAV-файл.

        Вызов выполняется через `python -m piper_tts` c PYTHONPATH,
        указывающим на каталог pypi_offline. Передача текста идёт через
        stdin, чтобы не создавать временных текстовых файлов.
        """
        cmd = [
            sys.executable, "-m", "piper_tts",
        ] + args_base + ["-f", str(wav)]
        try:
            result = run_command(
                cmd, input=sentence.encode("utf-8"),
                env=self.deps.piper_env(),
                check=True, capture_output=True,
                timeout=120,
            )
        except subprocess.CalledProcessError as exc:
            raise RuntimeError(
                "Ошибка синтеза: %s\nstderr: %s"
                % (exc, exc.stderr.decode("utf-8", "replace"))
            ) from exc
        except subprocess.TimeoutExpired:
            raise RuntimeError("Тайм-аут синтеза предложения") from None


class TTSApplication:
    """Координатор приложения: голоса + настройки + движок.

    Связывает слои в единый сценарий «озвучить файл» и предоставляет
    публичный метод run_synthesis, который вызывается из GUI.
    """

    def __init__(self, deps: DependencyManager, voice_mgr: VoiceManager):
        """Инициализирует приложение."""
        self.deps = deps
        self.voice_mgr = voice_mgr
        self.processor = TTSProcessor(deps, voice_mgr)

    def run_synthesis(self, input_txt: Path, voice_name: str, options: dict,
                      progress_cb, output: Path | None = None) -> Path:
        """Озвучивает txt-файл целиком и возвращает путь к MP3.

        По умолчанию итоговый MP3 получает то же имя, что и исходный
        текст (с расширением .mp3) и кладётся в тот же каталог. Если
        передан параметр output, используется заданный путь (важно для
        командной строки с опцией --output).

        :param output: необязательный путь к итоговому файлу.
        """
        text = input_txt.read_text(encoding="utf-8")
        if output is None:
            output = input_txt.with_suffix(".mp3")
        workdir = data_dir() / ("work." + str(abs(hash(str(input_txt))) % 100000))
        workdir.mkdir(parents=True, exist_ok=True)
        try:
            self.processor.process(
                text, voice_name, options, workdir, output, progress_cb,
            )
        finally:
            self._cleanup(workdir)
        return output

    @staticmethod
    def _cleanup(workdir: Path) -> None:
        """Очищает каталог промежуточных файлов и удаляет его."""
        for f in workdir.glob("*"):
            try:
                if f.is_dir():
                    shutil.rmtree(f, ignore_errors=True)
                else:
                    f.unlink()
            except OSError:
                pass
        try:
            workdir.rmdir()
        except OSError:
            pass


class App:
    """Графический интерфейс программы на базе tkinter.

    Предоставляет окно с выбором входного файла, голоса, детальными
    настройками голоса, кнопкой запуска, индикатором прогресса и
    журналом. Длительная озвучка выполняется в фоновом потоке; сообщения
    о прогрессе возвращаются в GUI через очередь tkinter.
    """

    def __init__(self, root: tk.Tk):
        """Строит интерфейс и запускает подготовку окружения.

        :param root: корневое окно tkinter.
        """
        _import_tkinter()          # гарантирует наличие модуля tkinter
        self.root = root
        self.deps = DependencyManager()
        self.voice_mgr = VoiceManager(data_dir() / "voices")
        self.app = None
        self.progress_queue = queue.Queue()

        root.title("%s — преобразование TXT в речь" % APP_NAME)
        root.geometry("720x640")
        root.minsize(640, 520)

        self._build_widgets()

        # Подписываем глобальный журнал команд на интерфейс программы,
        # чтобы все команды появлялись в поле журнала GUI.
        LOG.subscribe(self._log_global)

        # Первая самозагрузка окружения выполняется в отдельном потоке.
        threading.Thread(target=self._bootstrap, daemon=True).start()
        self.root.after(100, self._poll_queue)

    # ------------------------------------------------------------------
    def _build_widgets(self) -> None:
        """Строит все элементы графического интерфейса."""
        # Верхняя рамка: выбор файла.
        file_frame = ttk.LabelFrame(self.root, text="Входной файл (.txt)",
                                    padding=8)
        file_frame.pack(fill="x", padx=10, pady=6)
        self.file_var = tk.StringVar()
        ttk.Entry(file_frame, textvariable=self.file_var,
                  state="readonly").pack(
            side="left", fill="x", expand=True, padx=(0, 8))
        ttk.Button(file_frame, text="Обзор…", command=self._browse_file).pack(
            side="right")

        # Рамка голоса.
        voice_frame = ttk.LabelFrame(self.root, text="Голос", padding=8)
        voice_frame.pack(fill="x", padx=10, pady=6)
        self.voice_var = tk.StringVar(value=DEFAULT_VOICE)
        self.voice_combo = ttk.Combobox(
            voice_frame, textvariable=self.voice_var, state="readonly",
            values=self.voice_mgr.load(), width=40,
        )
        self.voice_combo.pack(side="left", padx=(0, 8))
        ttk.Button(voice_frame, text="Скачать новый голос…",
                   command=self._download_voice_dialog).pack(side="left")

        # Рамка настроек голоса.
        options_frame = ttk.LabelFrame(
            self.root, text="Детальные настройки голоса", padding=8,
        )
        options_frame.pack(fill="x", padx=10, pady=6)

        self.length_var = tk.DoubleVar(value=1.0)
        self.noise_var = tk.DoubleVar(value=0.667)
        self.noise_w_var = tk.DoubleVar(value=0.8)
        self.volume_var = tk.DoubleVar(value=1.0)
        self.silence_var = tk.DoubleVar(value=0.0)

        self._add_slider(options_frame, "Скорость (length-scale)",
                         self.length_var, 0.5, 2.0)
        self._add_slider(options_frame, "Шум (noise-scale)",
                         self.noise_var, 0.0, 1.5)
        self._add_slider(options_frame, "Ширина фонем (noise-w)",
                         self.noise_w_var, 0.0, 1.5)
        self._add_slider(options_frame, "Громкость",
                         self.volume_var, 0.1, 3.0)
        self._add_slider(options_frame, "Пауза после предложений, с",
                         self.silence_var, 0.0, 2.0)

        # Кнопки.
        buttons = ttk.Frame(self.root)
        buttons.pack(fill="x", padx=10, pady=6)
        self.start_button = ttk.Button(buttons, text="Озвучить",
                                       command=self._start)
        self.start_button.pack(side="left")
        self.status_var = tk.StringVar(value="Подготовка окружения…")
        ttk.Label(buttons, textvariable=self.status_var).pack(
            side="left", padx=10)

        # Прогресс.
        self.progress = ttk.Progressbar(
            self.root, mode="determinate", maximum=100,
        )
        self.progress.pack(fill="x", padx=10, pady=6)

        # Журнал.
        log_frame = ttk.LabelFrame(self.root, text="Журнал", padding=6)
        log_frame.pack(fill="both", expand=True, padx=10, pady=6)
        self.log_text = tk.Text(log_frame, state="disabled", height=12,
                                wrap="word")
        self.log_text.pack(fill="both", expand=True)

    # ------------------------------------------------------------------
    def _add_slider(self, parent, label, var, lo, hi) -> None:
        """Добавляет строку со слайдером (Scale) и меткой значения."""
        row = ttk.Frame(parent)
        row.pack(fill="x", pady=2)
        ttk.Label(row, text=label, width=30).pack(side="left")
        ttk.Scale(row, from_=lo, to=hi, variable=var,
                  orient="horizontal", length=200).pack(
            side="left", expand=True, fill="x")
        val = ttk.Label(row, textvariable=var, width=6)
        val.pack(side="right")
        var.trace_add("write", lambda *_: self._sync_label(var, val))

    @staticmethod
    def _sync_label(var, label) -> None:
        """Синхронизирует отображение значения слайдера."""
        label.config(text="%.2f" % var.get())

    def log(self, message: str) -> None:
        """Пишет строку в текстовый журнал."""
        self.log_text.config(state="normal")
        self.log_text.insert("end", message + "\n")
        self.log_text.see("end")
        self.log_text.config(state="disabled")

    def _log_global(self, level: str, message: str) -> None:
        """Колбэк для глобального журнала LOG.

        Вызывается из любых потоков (загрузка, синтез, склейка).
        Сообщение уходит в очередь прогресса и уже там, в потоке GUI,
        выводится в поле журнала. Запись «cmd» помечается префиксом «$».
        """
        if level == "cmd":
            self.progress_queue.put(("cmdline", "$ " + message))
        elif level == "dl":
            self.progress_queue.put(("logline", "[загрузка] Скачиваю: " + message))
        else:
            self.progress_queue.put(("logline", message))

    def _handle_logline(self, line: str) -> None:
        """Выводит строку журнала в поле журнала GUI."""
        self.log(line)

    # ------------------------------------------------------------------
    def _browse_file(self) -> None:
        """Открывает диалог выбора текстового файла .txt."""
        file = filedialog.askopenfilename(
            title="Выберите текстовый файл",
            filetypes=[("Текстовые файлы", "*.txt"), ("Все файлы", "*.*")],
        )
        if file:
            self.file_var.set(file)
            self.log("Выбран файл: %s" % file)

    # ------------------------------------------------------------------
    def _download_voice_dialog(self) -> None:
        """Показывает диалог скачивания голоса по имени."""
        win = tk.Toplevel(self.root)
        win.title("Скачать голос")
        win.geometry("480x160")
        ttk.Label(win, text="Имя голоса (например, ru_RU-denis-medium):").pack(
            padx=10, pady=8)
        entry_var = tk.StringVar()
        ttk.Entry(win, textvariable=entry_var, width=50).pack(padx=10)
        ttk.Label(win, textvariable=tk.StringVar()).pack(pady=6)

        def do_download():
            name = entry_var.get().strip()
            if not name:
                return
            win.destroy()
            self.start_button.config(state="disabled")
            threading.Thread(
                target=self._do_download_voice, args=(name,), daemon=True,
            ).start()

        ttk.Button(win, text="Скачать", command=do_download).pack(pady=6)

    def _do_download_voice(self, name: str) -> None:
        """Загружает голос в фоновом потоке и обновляет список."""
        def cb(msg):
            self.progress_queue.put(("log", msg))
        try:
            VoiceManager.download_voice_by_name(name, data_dir(), cb)
            self.progress_queue.put(("voices", None))
        except Exception as exc:
            self.progress_queue.put(("log", "Ошибка загрузки голоса: %r" % exc))
        finally:
            self.progress_queue.put(("enable", None))

    # ------------------------------------------------------------------
    def _bootstrap(self) -> None:
        """Подготавливает окружение при первом запуске (фоновый поток)."""
        def cb(msg):
            self.progress_queue.put(("log", msg))

        try:
            self.deps.ensure_environment(cb)
            self.app = TTSApplication(self.deps, self.voice_mgr)
            self.progress_queue.put(("status", "Готов к работе"))
            self.progress_queue.put(("ready", None))
        except Exception as exc:
            self.progress_queue.put(("log", "Ошибка подготовки: %r" % exc))
            self.progress_queue.put(("status", "Ошибка подготовки"))
        finally:
            self.progress_queue.put(("ready", None))
            self.progress_queue.put(("enable", None))

    # ------------------------------------------------------------------
    def _start(self) -> None:
        """Запускает озвучку выбранного файла (фоновый поток)."""
        src = self.file_var.get().strip()
        if not src:
            messagebox.showwarning("Нет файла", "Выберите текстовый файл")
            return
        if self.app is None:
            messagebox.showinfo("Подождите", "Окружение ещё не подготовлено")
            return
        self.start_button.config(state="disabled")
        options = {
            "length_scale": self.length_var.get(),
            "noise_scale": self.noise_var.get(),
            "noise_w_scale": self.noise_w_var.get(),
            "volume": self.volume_var.get(),
            "sentence_silence": self.silence_var.get(),
        }
        threading.Thread(
            target=self._worker, args=(Path(src), self.voice_var.get(), options),
            daemon=True,
        ).start()

    def _worker(self, src: Path, voice: str, options: dict) -> None:
        """Рабочий поток озвучки; шлёт сообщения о прогрессе в очередь."""
        work = data_dir() / ("work." + str(abs(hash(str(src))) % 100000))
        work.mkdir(parents=True, exist_ok=True)
        try:
            def progress(percent, msg):
                self.progress_queue.put(("progress", (percent, msg)))

            self.app.processor.process(
                src.read_text(encoding="utf-8"), voice, options, work,
                src.with_suffix(".mp3"), progress,
            )
            self.progress_queue.put(("done", (src, src.with_suffix(".mp3"))))
        except Exception as exc:
            self.progress_queue.put(("error", str(exc)))
        finally:
            # Очистка каталога промежуточных файлов.
            for f in work.glob("*"):
                try:
                    f.unlink()
                except OSError:
                    pass
            if work.exists():
                try:
                    work.rmdir()
                except OSError:
                    pass
            self.progress_queue.put(("enable", None))

    # ------------------------------------------------------------------
    def _poll_queue(self) -> None:
        """Периодически обрабатывает сообщения из очереди GUI.

        Запускается по таймеру tkinter (~10 раз в секунду). Это делает
        интерфейс отзывчивым, не блокируя поток GUI на время долгой
        обработки.
        """
        try:
            while True:
                kind, payload = self.progress_queue.get_nowait()
                if kind == "log":
                    self.log(payload)
                elif kind in ("logline", "cmdline"):
                    self._handle_logline(payload)
                elif kind == "status":
                    self.status_var.set(payload)
                elif kind == "progress":
                    percent, msg = payload
                    self.progress["value"] = percent
                    self.status_var.set(msg)
                elif kind == "voices":
                    self.voice_combo["values"] = self.voice_mgr.load()
                elif kind == "enable":
                    self.start_button.config(state="normal")
                elif kind == "ready":
                    pass
                elif kind == "done":
                    _, out = payload
                    self.progress["value"] = 100
                    self.status_var.set("Готово!")
                    self.log("Готово: %s" % out)
                    messagebox.showinfo("Готово", "Озвучено:\n%s" % out)
                elif kind == "error":
                    self.status_var.set("Ошибка")
                    self.log("Ошибка: %s" % payload)
                    messagebox.showerror("Ошибка", payload)
        except queue.Empty:
            pass
        self.root.after(100, self._poll_queue)


def run_cli(args_: argparse.Namespace) -> int:
    """Озвучивает файл из командной строки (режим сервера без GUI).

    Синтез выполняется тем же ядром, что и в графическом режиме, поэтому
    результат (MP3 с тем же именем) идентичен. В конце выводит путь к
    созданному файлу. Возвращает код возврата 0 при успехе, иначе 1.
    """
    def progress(*args):
        """Выводит статус операции в консоль.

        Обрабатывает оба формата вызова: стадийные сообщения
        колбэка зависимости (msg) и парные сообщения движка
        (percent, msg).
        """
        if len(args) == 2:
            percent, msg = args
            print("%3d%% %s" % (percent, msg))
        elif len(args) == 1:
            print(" - %s" % args[0])

    if args_.list_voices:
        deps = DependencyManager()
        # Для списка голосов достаточно менеджера голосов.
        vm = VoiceManager(data_dir() / "voices")
        for v in vm.load():
            print(v)
        return 0

    input_path = Path(args_.text)
    if not input_path.exists():
        print("Ошибка: файл не найден: %s" % input_path, file=sys.stderr)
        return 1

    # Журнал команд уже дублируется в консоль (см. CommandLogger._emit),
    # поэтому дополнительная подписка здесь не требуется.

    deps = DependencyManager()
    ok = deps.ensure_environment(progress)
    if not ok:
        print("Ошибка: не удалось подготовить окружение.", file=sys.stderr)
        return 1

    voice = args_.voice or DEFAULT_VOICE
    vm = VoiceManager(data_dir() / "voices")
    if not vm.is_downloaded(voice):
        print("Ошибка: голос %s не загружен." % voice, file=sys.stderr)
        return 1

    options = {
        "length_scale": args_.length_scale,
        "noise_scale": args_.noise_scale,
        "noise_w_scale": args_.noise_w_scale,
        "volume": args_.volume,
        "sentence_silence": args_.sentence_silence,
    }
    app = TTSApplication(deps, vm)
    try:
        out = app.run_synthesis(
            input_path, voice, options, progress,
            Path(args_.output) if args_.output else None,
        )
    except Exception as exc:                    # синтез или склейка
        print("Ошибка: %s" % exc, file=sys.stderr)
        return 1
    print("Готово: %s" % out)
    return 0


def build_parser() -> argparse.ArgumentParser:
    """Возвращает парсер аргументов командной строки."""
    p = argparse.ArgumentParser(
        prog="txt2mp3_tts.py",
        description="Преобразование текстового файла TXT в речь (TTS) в MP3.",
    )
    p.add_argument("--cli", action="store_true",
                   help="запуск из командной строки (без графического интерфейса)")
    p.add_argument("text", nargs="?", type=str,
                   help="путь к текстовому файлу .txt (только с --cli)")
    p.add_argument("--voice", type=str, default=None,
                   help="имя голоса (по умолчанию: %s)" % DEFAULT_VOICE)
    p.add_argument("--output", type=str, default=None,
                   help="путь к выходному MP3 (по умолчанию — как у входного)")
    p.add_argument("--length-scale", type=float, default=1.0,
                   help="скорость речи (0.5 .. 2.0, по умолчанию 1.0)")
    p.add_argument("--noise-scale", type=float, default=0.667,
                   help="шум генератора (по умолчанию 0.667)")
    p.add_argument("--noise-w-scale", type=float, default=0.8,
                   help="ширина фонем (по умолчанию 0.8)")
    p.add_argument("--volume", type=float, default=1.0,
                   help="громкость (по умолчанию 1.0)")
    p.add_argument("--sentence-silence", type=float, default=0.0,
                   help="пауза после предложений в секундах")
    p.add_argument("--list-voices", action="store_true",
                   help="показать список доступных голосов")
    return p


def main(argv=None) -> int:
    """Точка входа: запускает CLI или графический интерфейс.

    Если указан флаг --cli или присутствует позиционный аргумент text,
    выполняется командный режим; иначе открывается GUI tkinter.
    """
    parser = build_parser()
    args_ = parser.parse_args(argv)

    if args_.cli or args_.text or args_.list_voices:
        return run_cli(args_)

    # Графический режим. Требуется tkinter.
    _import_tkinter()
    root = tk.Tk()
    App(root)
    root.mainloop()
    return 0


if __name__ == "__main__":
    sys.exit(main())
