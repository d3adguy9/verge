# VERGE 0.4.0 для FL Studio на Apple Silicon

Workflow **Build VERGE for Apple Silicon** собирает VST3 на macOS и выгружает архив под arm64. После сборки скачай артефакт **VERGE-0.4.0-macos-arm64** в GitHub Actions. Внутренний файл `VERGE-0.4.0-macos-arm64.zip` можно отправить другу.

## Установка VST3

1. Закрой FL Studio и распакуй `VERGE-0.4.0-macos-arm64.zip`.
2. В Finder нажми **⌘ + Shift + G** и открой `~/Library/Audio/Plug-Ins/`. При необходимости создай там папку `VST3` и скопируй в неё `VERGE.vst3` целиком.
3. Открой **FL Studio → Options → Manage plugins → Find installed plugins**. Добавь **VERGE** в слот эффектов микшера.

Тестовая сборка подписывается ad hoc. Если macOS покажет предупреждение при сканировании, сообщи его точный текст. Для распространения с нотарификацией нужен сертификат Developer ID.

## Сборка на Mac

Для локальной сборки на Apple Silicon нужен Xcode или Command Line Tools.

```bash
bash Source/mac/build-m4.sh
```

Скрипт сохранит `Source/dist/VERGE-0.4.0-macos-arm64.zip`. Он использует JUCE 8.0.8 и нацеливается на macOS 13 и новее. Графика корпуса и Barlow Semi Condensed встроены в VST3.
