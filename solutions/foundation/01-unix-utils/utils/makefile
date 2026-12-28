OBJECT := ../build/cat.o ../build/cp.o ../build/echo.o ../build/grep.o ../build/head.o ../build/hexdump.o ../build/wc.o

../build/utils: $(OBJECT) utils.c utils.h
	cc -std=c17 -Wall -Wextra -g utils.c $(OBJECT) -o ../build/utils

../build/cat.o: cat.c utils.h
	cc -std=c17 -Wall -Wextra -c cat.c -o ../build/cat.o

../build/cp.o: cp.c utils.h
	cc -std=c17 -Wall -Wextra -c cp.c -o ../build/cp.o

../build/echo.o: echo.c utils.h
	cc -std=c17 -Wall -Wextra -c echo.c -o ../build/echo.o

../build/grep.o: grep.c utils.h
	cc -std=c17 -Wall -Wextra -c grep.c -o ../build/grep.o

../build/head.o: head.c utils.h
	cc -std=c17 -Wall -Wextra -c head.c -o ../build/head.o

../build/hexdump.o: hexdump.c utils.h
	cc -std=c17 -Wall -Wextra -c hexdump.c -o ../build/hexdump.o

../build/wc.o: wc.c utils.h
	cc -std=c17 -Wall -Wextra -c wc.c -o ../build/wc.o

test: ../build/utils
	./test.sh


