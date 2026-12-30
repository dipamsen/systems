playlist: ./build/playlist
wordfreq: ./build/wordfreq

./build/playlist: playlist.c | build
	cc -std=c17 -Wall -Wextra -fsanitize=address,undefined -fno-omit-frame-pointer  playlist.c -o build/playlist

./build/wordfreq: wordfreq.c | build
	cc -std=c17 -Wall -Wextra -fsanitize=address,undefined -fno-omit-frame-pointer  wordfreq.c -o build/wordfreq


build: 
	mkdir -p build

.PHONY: playlist wordfreq