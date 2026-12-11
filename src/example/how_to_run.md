# Running the example

Build and run the demo from the repository root:

```sh
gcc -std=c11 -Wall -Wextra -o example src/example/main.c
./example write out.tccf src/example/test.txt
./example read out.tccf
```

This writes `test.txt` into a TCCF file and then reads it back.

## Notes

- This is a small demo, not a library. There is no reusable lib yet.
- The writer never compresses. The reader skips compressed entries with a warning.
- Do not copy these commands or this code line for line into your own writer. The demo loads whole files into memory and only supports ASCII entry names, so it is not meant for production use.
