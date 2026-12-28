reverse: ./build/reverse ./build/reverse-san
number: ./build/number
fields: ./build/fields
span: ./build/span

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

build:
	mkdir -p build

.PHONY: reverse number fields span
