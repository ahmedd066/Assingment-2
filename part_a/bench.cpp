#include <thread>
#include <vector>
#include <chrono>
#include <cstdio>
int main() {
  int P = std::thread::hardware_concurrency(), R = 1000;
  auto t0 = std::chrono::steady_clock::now();
  for (int r = 0; r < R; r++) {
    std::vector<std::thread> v;
    for (int i = 0; i < P; i++) v.emplace_back([]{});
    for (auto& t : v) t.join();
  }
  double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() / R;
  printf("P=%d avg create+join per round: %.1f us\n", P, us);
}
