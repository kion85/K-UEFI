#include <iostream>
#include <string>
#include <vector>

int main(int argc, char **argv) {
  std::vector<std::string> arguments(argv + 1, argv + argc);
  std::cout << "Hello from C++20 on AuroraOS!\n";
  for (std::size_t index = 0; index < arguments.size(); ++index) {
    std::cout << "argument " << index + 1 << ": " << arguments[index] << '\n';
  }
  return 0;
}
