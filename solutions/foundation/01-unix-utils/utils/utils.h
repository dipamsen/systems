#ifndef UTILS_H
#define UTILS_H

typedef int (*handler)(int argc, char **argv);

int cat(int argc, char **argv);
int cp(int argc, char **argv);
int echo(int argc, char **argv);
int grep(int argc, char **argv);
int head(int argc, char **argv);
int hexdump(int argc, char **argv);
int wc(int argc, char **argv);

#endif // UTILS_H