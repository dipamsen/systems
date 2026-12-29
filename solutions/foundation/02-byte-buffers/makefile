reverse: ./build/reverse ./build/reverse-san
number: ./build/number
fields: ./build/fields
span: ./build/span
bytes: ./build/libbytes.a ./build/pick ./build/grep

./build/reverse: reverse.c bytearray.c bytearray.h | build
	cc -std=c17 -Wall -Wextra -g reverse.c bytearray.c -o ./build/reverse

./build/reverse-san: reverse.c bytearray.c bytearray.h | build
	cc -std=c17 -Wall -Wextra -fsanitize=address,undefined -fno-omit-frame-pointer -g reverse.c bytearray.c -o ./build/reverse-san

./build/number: number.c bytearray.c bytearray.h | build
	cc -std=c17 -Wall -Wextra -g number.c bytearray.c -o ./build/number

./build/fields:	fields.c bytearray.c bytearray.h | build
	cc -std=c17 -Wall -Wextra -fsanitize=address,undefined -fno-omit-frame-pointer fields.c bytearray.c -o ./build/fields

./build/span: span.c bytearray.c bytearray.h | build
	cc -std=c17 -Wall -Wextra -fsanitize=address,undefined -fno-omit-frame-pointer span.c bytearray.c -o ./build/span

./build/libbytes.a: libbytes/bytes.c libbytes/bytes.h | build
	cc -std=c17 -Wall -Wextra -fsanitize=address,undefined -fno-omit-frame-pointer libbytes/bytes.c -c -o ./build/bytes.o
	ar rcs build/libbytes.a build/bytes.o

./build/pick: ./build/libbytes.a libbytes/pick.c libbytes/bytes.h
	cc -std=c17 -Wall -Wextra -fsanitize=address,undefined -fno-omit-frame-pointer libbytes/pick.c -Lbuild -lbytes -o ./build/pick

./build/grep: ./build/libbytes.a libbytes/grep.c libbytes/bytes.h
	cc -std=c17 -Wall -Wextra -fsanitize=address,undefined -fno-omit-frame-pointer libbytes/grep.c -Lbuild -lbytes -o ./build/grep

build:
	mkdir -p build

.PHONY: reverse number fields span bytes
