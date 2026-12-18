# Лабораторная работа 2. Параллельная фильтрация изображений

Автор — Кочкожаров И.В.

Программа размывает полутоновое изображение фильтром Гаусса. MPI-процессы получают вертикальные полосы с перекрытиями и выполняют два прохода свёртки. Готовые полосы собираются на ранге 0.

## Запуск

Понадобятся MPI (`mpicc` и `mpiexec`), Python 3.11+ и `uv`. Из каталога `lab2` выполните:

```bash
./build_demo.sh
./convert_image.sh "фото.jpg" "filtered.png"
```

Первая команда сохраняет сравнение до и после фильтрации в `res/demo.png`. Вторая обрабатывает ваше фото и сохраняет результат в `filtered.png`.

## Замеры

```bash
./run_benchmark.sh
uv run --locked plot_benchmark.py res/benchmark.csv res/scaling.pdf
```

Скрипт измеряет время на 1–10 MPI-процессах. Вторая команда строит график ускорения по CSV.

[Презентация](presentation.pdf) · [Замеры для презентации](assets/benchmark.csv)

Фото для демонстрации — Dirk Vorderstraße, CC BY 3.0. Для фильтрации оно переведено в оттенки серого. [Оригинал на Wikimedia Commons](https://commons.wikimedia.org/wiki/File:Golden_retriever_stehfoto.jpg) · [Лицензия](https://creativecommons.org/licenses/by/3.0/)
