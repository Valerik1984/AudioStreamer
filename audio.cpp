#include "audio.h"
#include <portaudio.h>
#include <span>
#include <format>  // C++20
#include <iostream>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
#define close closesocket
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#endif

#define SAMPLE_RATE 44100
#define FRAMES_PER_BUFFER 128
#define CHANNELS 1

static int sock = -1;
static struct sockaddr_in dest_addr;
static PaStream* stream = nullptr;

extern "C" {

int init_network(const char* ip, int port) {
#ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2,2), &wsa) != 0) {
        std::cerr << std::format("WSAStartup failed: {}\n", WSAGetLastError());
        return -1;
    }
#endif

    sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) {
        std::cerr << "Socket creation failed\n";
        return -1;
    }

    memset(&dest_addr, 0, sizeof(dest_addr));
    dest_addr.sin_family = AF_INET;
    dest_addr.sin_port = htons(static_cast<uint16_t>(port));
    if (inet_pton(AF_INET, ip, &dest_addr.sin_addr) <= 0) {
        std::cerr << std::format("Invalid IP: {}\n", ip);
        close_network();
        return -1;
    }

    std::cout << std::format("Network initialized to {}:{}\n", ip, port);
    return 0;
}

void close_network() {
    if (sock >= 0) {
        close(sock);
        sock = -1;
    }
#ifdef _WIN32
    WSACleanup();
#endif
    std::cout << "Network closed\n";
}

static int paCallback(const void* inputBuffer, void* /*outputBuffer*/,
                      unsigned long framesPerBuffer,
                      const PaStreamCallbackTimeInfo* /*timeInfo*/,
                      PaStreamCallbackFlags /*statusFlags*/,
                      void* /*userData*/) {
    if (sock >= 0 && inputBuffer) {
        const auto* input = static_cast<const int16_t*>(inputBuffer);
        std::span<const int16_t> audioData(input, framesPerBuffer * CHANNELS);
        sendto(sock, reinterpret_cast<const char*>(audioData.data()),
               static_cast<int>(audioData.size_bytes()), 0,
               reinterpret_cast<struct sockaddr*>(&dest_addr), sizeof(dest_addr));
    }
    return paContinue;
}

int start_stream() {
    PaError err = Pa_Initialize();
    if (err != paNoError) {
        std::cerr << std::format("PortAudio init failed: {}\n", Pa_GetErrorText(err));
        return -1;
    }

    err = Pa_OpenDefaultStream(&stream,
                               CHANNELS,           // input channels
                               0,                  // output channels
                               paInt16,            // sample format
                               SAMPLE_RATE,
                               FRAMES_PER_BUFFER,
                               paCallback,         // ← просто указатель на функцию
                               nullptr);           // user data

    if (err != paNoError) {
        std::cerr << std::format("Stream open failed: {}\n", Pa_GetErrorText(err));
        Pa_Terminate();
        return -1;
    }

    err = Pa_StartStream(stream);
    if (err != paNoError) {
        std::cerr << std::format("Stream start failed: {}\n", Pa_GetErrorText(err));
        Pa_CloseStream(stream);
        Pa_Terminate();
        return -1;
    }

    std::cout << "Audio stream started (low latency mode)\n";
    return 0;
}

void stop_stream() {
    if (stream) {
        Pa_StopStream(stream);
        Pa_CloseStream(stream);
        stream = nullptr;
    }
    Pa_Terminate();
    std::cout << "Audio stream stopped\n";
}

}  // extern "C"