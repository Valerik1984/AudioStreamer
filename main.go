package main

// #cgo CXXFLAGS: -std=c++20
// #cgo LDFLAGS: -lportaudio -lstdc++ -lws2_32
// #include "audio.h"
import "C"

import (
	"encoding/json"
	"fmt"
	"net/http"
	"os"
	"os/signal"
	"runtime"
	"sync"
	"syscall"
)

type Settings struct {
	IP   string `json:"ip"`
	Port int    `json:"port"`
}

var streaming bool
var mu sync.Mutex

func main() {
	// Ловим Ctrl+C для чистого завершения
	c := make(chan os.Signal, 1)
	signal.Notify(c, os.Interrupt, syscall.SIGTERM)
	go func() {
		<-c
		fmt.Println("\nShutting down gracefully...")
		mu.Lock()
		if streaming {
			C.stop_stream()
			C.close_network()
			streaming = false
		}
		mu.Unlock()
		os.Exit(0)
	}()

	http.HandleFunc("/", serveFront)
	http.HandleFunc("/start", handleStart)
	http.HandleFunc("/stop", handleStop)
	fmt.Println("Server started at http://localhost:8080")
	http.ListenAndServe(":8080", nil)
}
func serveFront(w http.ResponseWriter, r *http.Request) {
	html := `<!DOCTYPE html>
<html>
<head><title>Audio Streamer</title></head>
<body>
<h1>Audio Stream Settings</h1>
<form id="settingsForm">
	<label>Receiver IP:</label><input type="text" id="ip" value="127.0.0.1"><br>
	<label>Receiver Port:</label><input type="number" id="port" value="1234"><br>
	<button type="button" onclick="startStreaming()">Start Streaming</button>
	<button type="button" onclick="stopStreaming()">Stop Streaming</button>
</form>
<script>
function startStreaming() {
	const ip = document.getElementById('ip').value;
	const port = parseInt(document.getElementById('port').value);
	fetch('/start', {method: 'POST', headers: {'Content-Type': 'application/json'},
		body: JSON.stringify({ip: ip, port: port})})
		.then(res => res.text()).then(alert);
}
function stopStreaming() {
	fetch('/stop').then(res => res.text()).then(alert);
}
</script>
</body>
</html>`
	w.Header().Set("Content-Type", "text/html")
	fmt.Fprint(w, html)
}

func handleStart(w http.ResponseWriter, r *http.Request) {
	mu.Lock()
	defer mu.Unlock()
	if streaming {
		fmt.Fprint(w, "Already streaming")
		return
	}

	var settings Settings
	if err := json.NewDecoder(r.Body).Decode(&settings); err != nil {
		http.Error(w, err.Error(), http.StatusBadRequest)
		return
	}

	ipC := C.CString(settings.IP)
	defer runtime.KeepAlive(ipC)

	if C.init_network(ipC, C.int(settings.Port)) != 0 {
		fmt.Fprint(w, "Network init failed")
		return
	}

	if C.start_stream() != 0 {
		C.close_network()
		fmt.Fprint(w, "Audio start failed")
		return
	}

	streaming = true
	fmt.Fprint(w, "Streaming started")
}

func handleStop(w http.ResponseWriter, r *http.Request) {
	mu.Lock()
	defer mu.Unlock()
	if !streaming {
		fmt.Fprint(w, "Not streaming")
		return
	}

	C.stop_stream()
	C.close_network()
	streaming = false
	fmt.Fprint(w, "Streaming stopped")
}