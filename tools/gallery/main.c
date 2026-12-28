// Executed in a dedicated child process. Only the signed APK supplies its Python home.
#include <sys/prctl.h>
#include <signal.h>
#include <unistd.h>
extern int Py_BytesMain(int, char **);
int main(int argc, char **argv) {
    prctl(PR_SET_PDEATHSIG, SIGTERM);
    if (getppid() == 1) return 1;
    nice(8);
    return Py_BytesMain(argc, argv);
}
