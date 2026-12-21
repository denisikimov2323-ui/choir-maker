# CHOIR MAKER — сборка через GitHub без Visual Studio

1. Создай аккаунт на https://github.com/ и войди.
2. Нажми **New repository**, назови его `choir-maker`, затем **Create repository**.
3. В репозитории выбери **Add file → Upload files**.
4. Распакуй ZIP и загрузи все файлы и папки из `CHOIR_MAKER`, включая скрытую папку `.github`.
5. Нажми **Commit changes**.
6. Перейди во вкладку **Actions**, выбери **Build CHOIR MAKER VST3** и нажми **Run workflow**.
7. Дождись завершения с зелёной галочкой, открой запуск и скачай архив из раздела **Artifacts** — `CHOIR-MAKER-Windows-VST3`.
8. Распакуй архив и скопируй всю папку `CHOIR MAKER.vst3` в `C:\Program Files\Common Files\VST3\`.
9. Перезапусти FL Studio и обнови список плагинов в Plugin Manager.

Если GitHub Actions попросит разрешить выполнение workflows — подтверди. Если сборка упадёт, открой шаг с красным крестиком и сохрани текст ошибки.

## Важно
Это исходники, а не готовый скомпилированный VST3. GitHub собирает его на удалённом Windows-сервере. Сборка требует доступа к GitHub и скачивания JUCE из официального репозитория. Проверь лицензию JUCE перед коммерческим распространением.
