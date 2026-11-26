#include <cstdio>
#include <controlmodule.h>

ControlModule   *cm=ControlModule::get();

extern "C" void app_main(void)  {
    cm->start();
}
