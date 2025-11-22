.PHONY: run build clean

run:
	go run .

build:
	go build -o streamer.exe

clean:
	rm -f streamer.exe