# Зависимости AxGram Desktop 7.6.0

Выполните один раз в корне чистой копии до запуска CMake.

```sh
git submodule update --init --recursive
git -C cmake apply ../patches/cmake_helpers-local.patch
git -C Telegram/lib_tl apply ../../patches/lib_tl.patch
git -C Telegram/codegen apply ../../patches/codegen.patch
git -C Telegram/lib_ui apply ../../patches/lib_ui.patch
```
