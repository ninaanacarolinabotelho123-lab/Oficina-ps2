#ifndef SAVE_H
#define SAVE_H
int save_write(const void *data, int size); // 1 = gravou
int save_read(void *data, int size);        // 1 = leu um save valido
#endif
