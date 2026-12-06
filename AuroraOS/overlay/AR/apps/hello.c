#include <stdio.h>
#include <sys/utsname.h>

int main(int argc, char **argv) {
  struct utsname name;
  if (uname(&name) == 0) {
    printf("AuroraOS C application on %s %s\n", name.sysname, name.release);
  }
  for (int index = 1; index < argc; ++index) {
    printf("argument %d: %s\n", index, argv[index]);
  }
  return 0;
}
