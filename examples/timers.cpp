// package main
//
// import (
//     "fmt"
//     "time"
// )
//
// func main() {
//     timer1 := time.NewTimer(2 * time.Second)
//
//     <-timer1.C
//     fmt.Println("Timer 1 fired")
//
//     timer2 := time.NewTimer(time.Second)
//     go func() {
//         <-timer2.C
//         fmt.Println("Timer 2 fired")
//     }()
//     stop2 := timer2.Stop()
//     if stop2 {
//         fmt.Println("Timer 2 stopped")
//     }
//
//     time.Sleep(2 * time.Second)
// }

#include <eo/fmt.h>
#include <eo/time.h>

using namespace eo;

func<> eo_main() {
  auto timer1 = time::NewTimer(time::Duration{2000000000});

  co_await *timer1->C;
  fmt::Println("Timer 1 fired");

  auto timer2 = time::NewTimer(time::Second);
  go([=]() -> func<> {
    co_await *timer2->C;
    fmt::Println("Timer 2 fired");
  });
  auto stop2 = time::Timer::Stop(timer2);
  if (stop2) {
    fmt::Println("Timer 2 stopped");
  }

  co_await time::Sleep(time::Duration{2000000000});
}
