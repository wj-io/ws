// Optional interop peer. Build inside a trusted wtools reference checkout;
// never make the WS build depend on Go or execute extension entries in check.
package main

import (
	"bytes"
	"fmt"
	"github.com/wj-io/wtools/net/wcp"
	"github.com/wj-io/wtools/net/wnetobj"
	"os"
	"time"
)

func main() {
	if len(os.Args) != 3 {
		panic("usage: peer server|client address")
	}
	if os.Args[1] == "server" {
		s := wcp.NewServer(wcp.ServerConfig{Addr: os.Args[2]}, func(s *wcp.Session, b wnetobj.IWNetBuf) {
			if err := s.SendBuf(b); err != nil {
				panic(err)
			}
		})
		s.SetOnError(func(e error) { fmt.Fprintln(os.Stderr, e) })
		if err := s.Start(); err != nil {
			panic(err)
		}
		defer s.Close()
		fmt.Println(s.Addr().String())
		select {}
	}
	done := make(chan bool, 1)
	payload := bytes.Repeat([]byte("g"), 70000)
	c := wcp.NewClient(wcp.ClientConfig{RemoteAddr: os.Args[2]}, func(b wnetobj.IWNetBuf) {
		data := b.GetBinary(b.GetWriteIndex() - b.GetReadIndex())
		done <- bytes.Equal(data, payload)
	})
	c.SetOnError(func(e error) { fmt.Fprintln(os.Stderr, e) })
	if err := c.Start(); err != nil {
		panic(err)
	}
	defer c.Close()
	if err := c.Send(payload); err != nil {
		panic(err)
	}
	select {
	case ok := <-done:
		if !ok {
			panic("payload mismatch")
		}
	case <-time.After(8 * time.Second):
		panic("timeout")
	}
	fmt.Println("GO_WCP_OK")
}
