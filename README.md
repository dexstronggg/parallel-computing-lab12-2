# Лабораторная работа № 12. Часть 2

## Гибридное программирование. MPI + OpenMP на C++

[Отчёт с результатами и выводами](report.md) · [Сводная таблица](report/summary.csv) · [Исходные измерения](report/raw)

| Параметр | Значение |
|---|---|
| Дисциплина | Параллельные вычисления |
| Студент | Юрьев Илья |
| Группа | ПИН-м-о-26-1 |
| Среда измерений | Windows 11 Pro · MSVC 14.41 · Intel MPI |

![Время решения, ускорение и эффективность](report/cg.png)

## Структура

| Файлы | Назначение |
|---|---|
| [src/main.cpp](src/main.cpp) | Инициализация MPI, режимы запуска, тесты и сбор измерений |
| [src/common.hpp](src/common.hpp) | Приветствие, распределение строк, привязка потоков, умножение матрицы на вектор |
| [src/cg.hpp](src/cg.hpp) | Метод сопряжённых градиентов и контроль точности |
| [build.ps1](build.ps1), [Makefile](Makefile) | Сборка для Windows и Linux |
| [run.ps1](run.ps1) | Локальные тесты и три серии измерений |
| [scripts/analyze.py](scripts/analyze.py) | Проверка CSV, расчёт показателей и графики |
| [slurm/hello.sh](slurm/hello.sh), [slurm/measure.sh](slurm/measure.sh) | Задания для кластера |

## Сборка на Windows

Нужны Visual Studio 2022 с инструментами C++ и Python 3.12. Команды выполняются из папки проекта в PowerShell. Для Intel MPI лучше выбрать путь к окружению без кириллицы.

~~~powershell
$venv = "$env:LOCALAPPDATA\mpi-lab12-2"
py -3.12 -m venv $venv
& "$venv\Scripts\python.exe" -m pip install -r requirements.txt
$env:Path = "$venv\Scripts;$venv\Library\bin;$env:Path"
.\build.ps1 -Sdk "$venv\Library"
~~~

В каталоге `build` создаются две программы — `hybrid.exe` с OpenMP и `mpi.exe` без OpenMP. При наличии отдельного SDK в параметре `-Sdk` указывается папка с файлами `include/mpi.h` и `lib/impi.lib`.

## Проверка и измерения

~~~powershell
$env:I_MPI_FABRICS = 'shm'
$env:I_MPI_PIN = '0'
$env:OMP_NUM_THREADS = '4'
mpiexec -n 2 .\build\hybrid.exe hello
mpiexec -n 2 .\build\hybrid.exe check
mpiexec -n 8 .\build\mpi.exe check
~~~

Режим hello выводит номера процессов и потоков. Режим check проверяет умножение, решение систем и случай нулевой правой части. Режим bench принимает путь для записи одной таблицы, например `mpiexec -n 2 .\build\hybrid.exe bench example.csv`.

Для обработки приложенных результатов достаточно `python scripts/analyze.py`. Полное повторение заменяет данные в report.

~~~powershell
.\run.ps1
python scripts/analyze.py
~~~

Сценарий рассчитан на один компьютер с 12 доступными логическими процессорами. При заданной переменной LAB_PIN в Windows сначала выбирается один логический процессор каждого физического ядра, затем оставшиеся логические процессоры. Для запуска без привязки вне сценария нужно убрать LAB_PIN из окружения.

В имени файла `r1_p2_t4.csv` обозначены первая серия, два процесса и четыре потока на процесс. Время в столбцах `wall`, `cpu` и `mpi` указано в секундах за всю пробу. Столбец `repeat` содержит число повторений. В [сводной таблице](report/summary.csv) значения `ms`, `q25` и `q75` — медиана и границы центральных 50 % замеров в миллисекундах за одно умножение (`ax`) или полное решение системы (`cg`).

## Сборка на Linux и запуск через Slurm

После загрузки модулей GCC и MPI на кластере выполнить из корня проекта следующие команды.

~~~bash
make
OMP_NUM_THREADS=4 mpiexec -n 2 ./build/hybrid check
sbatch slurm/hello.sh
sbatch slurm/measure.sh
~~~

Для приветствия запрашиваются два узла по четыре ядра, для замеров — четыре узла по 14 ядер. На одних и тех же узлах по очереди запускаются 56 однопоточных процессов и четыре процесса по 14 потоков. Если на кластере используется PMIx, перед отправкой выполните `export MPI_PLUGIN=pmix`. Доступные модули показывает команда `srun --mpi=list`. Кластерные CSV записываются отдельно в `report/cluster`. Сценарий анализа рассчитан на локальную серию.
