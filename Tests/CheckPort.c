// CI-only local lookup. No client data or simulated user events.
#include <mach/mach.h>
#include <servers/bootstrap.h>

int main(void) {
    mach_port_t port = MACH_PORT_NULL;
    char name[] = "com.serenbuild.inputmethod.PinYinAnything_Connection";
    if (bootstrap_look_up(bootstrap_port, name, &port) != KERN_SUCCESS) return 1;
    mach_port_deallocate(mach_task_self(), port);
    return 0;
}
