#include "scheduler.h"
#include <iostream>

int main() {
  TTaskScheduler tasks;
  auto width = tasks.add([] { return 7; });
  auto height = tasks.add([] { return 6; });
  auto area = tasks.add([](int w, int h) { return w * h; },
                        tasks.getFutureResult<int>(width),
                        tasks.getFutureResult<int>(height));
  std::cout << tasks.getResult<int>(area) << '\n';
}
