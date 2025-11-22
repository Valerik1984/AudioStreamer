#ifndef AUDIO_H
#define AUDIO_H

#ifdef __cplusplus
extern "C" {
#endif

int init_network(const char* ip, int port);
void close_network(void);
int start_stream(void);
void stop_stream(void);

#ifdef __cplusplus
}
#endif

#endif // AUDIO_H