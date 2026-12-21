# CHOIR MAKER — исходный проект VST3 для FL Studio (Windows)

Это первая исходная версия проекта JUCE. Она создаёт VST3-аудиоэффект с интерфейсом и параметрами:

- Voices: 1–100 слоёв
- Choir Amount
- Pitch Spread
- Timing
- Stereo Width
- Humanize
- Dry/Wet
- Output

## Важно о текущем DSP

Это ранний прототип эффекта «многослойный хор»: он создаёт независимые задержанные, слегка модулированные и панорамированные копии входного вокала. Он даёт эффект ширины/хорового удвоения, но пока **не является полноценным формант-сохраняющим питч-шифтером и не синтезирует настоящие отдельные голоса**. Для следующей версии нужно добавить качественный алгоритм независимого изменения высоты и формант, а также режимы мужского/женского/детского хора.

## Сборка VST3

1. Установи Visual Studio 2022 с workload **Desktop development with C++**.
2. Установи CMake и Git.
3. Открой x64 Native Tools Command Prompt for VS 2022.
4. Перейди в папку проекта и выполни:

```bat
cmake -S . -B build -A x64
cmake --build build --config Release --target ChoirMaker_VST3
```

CMake загрузит JUCE 8.0.6 из официального репозитория. Нужен интернет при первой конфигурации.

Готовый VST3 обычно будет находиться в:

`build/ChoirMaker_artefacts/Release/VST3/CHOIR MAKER.vst3`

Скопируй папку `CHOIR MAKER.vst3` в:

`C:\Program Files\Common Files\VST3\`

Затем открой FL Studio и выполни Plugin Manager → Find installed plugins.

## Использование

Добавь CHOIR MAKER в слот FX вокальной дорожки. Начни с 8–16 Voices, Choir Amount 50–70%, Pitch Spread 5–12 cents, Timing 8–18 ms, Stereo Width 70–90%, Humanize 40–60%. Для плотного хора увеличивай Voices постепенно и следи за фазовыми отменами.

## Статус

Предоставлен исходный проект для сборки. Это ещё не скомпилированный бинарный VST3. Перед использованием в важных проектах проверь его на тестовой копии сессии.
