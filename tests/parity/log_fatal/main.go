// log.Fatal writes its message and ends the program with os.Exit(1), so deferred calls do not
// run. os.Stdout is the writer of a log.Logger and of a slog.TextHandler.
package main

import (
	"fmt"
	"log"
	"log/slog"
	"os"
)

func removeTime(_ []string, a slog.Attr) slog.Attr {
	if a.Key == slog.TimeKey {
		return slog.Attr{}
	}
	return a
}

func main() {
	defer fmt.Println("deferred: not printed")
	fmt.Println("start")
	l := slog.New(slog.NewTextHandler(os.Stdout, &slog.HandlerOptions{ReplaceAttr: removeTime}))
	l.Info("to stdout", "n", 1)
	log.SetOutput(os.Stdout)
	log.SetFlags(0)
	log.SetPrefix("fatal: ")
	log.Print("print")
	fmt.Println(log.Writer() == os.Stdout)
	log.Fatalf("bye %d", 1)
	fmt.Println("not reached")
}
