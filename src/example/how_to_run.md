gcc -std=c11 -Wall -Wextra -g -fsanitize=address,undefined \
    -Isrc/include src/lib/tccf.c src/example/main.c -o example

./example src/example/out.tccf
