#include "uart.h"
#include "FileSystem.h"

extern int main();

extern "C" void startup(){
    init_uart();
    init_filesystem();
    main();
    while(1);   // Loop forever if main returns
}