#include <stdio.h>
#include <errno.h>
int main(void){ FILE*f=fopen("hello.exe","wb"); printf("f=%p errno=%d\n",(void*)f,errno); if(f){fputc('x',f);fclose(f);} }
