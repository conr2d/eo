// https://gobyexample.com/tickers
//
// package main
//
// import (
//     "fmt"
//     "time"
// )
//
// func main() {
//     ticker := time.NewTicker(500 * time.Millisecond)
//     done := make(chan bool)
//
//     go func() {
//         for {
//             select {
//             case <-done:
//                 return
//             case t := <-ticker.C:
//                 fmt.Println("Tick at", t)
//             }
//         }
//     }()
//
//     time.Sleep(1600 * time.Millisecond)
//     ticker.Stop()
//     done <- true
//     fmt.Println("Ticker stopped")
// }

#include <eo/fmt.h>
#include <eo/time.h>

using namespace eo;

func<> eo_main() {
  auto ticker = time::NewTicker(time::Duration{500000000});
  auto done = make_chan<bool>();

  go([&]() -> func<> {
    for (;;) {
      switch (auto select = Select{*done, *ticker->C}; co_await select.index()) {
      case 0: {
        co_return;
      }
      case 1: {
        auto t = select.recv<1>();
        fmt::Println("Tick at", t);
        break;
      }
      }
    }
  });

  co_await time::Sleep(time::Duration{1600000000});
  time::Ticker::Stop(ticker);
  co_await (done << true);
  fmt::Println("Ticker stopped");
}
