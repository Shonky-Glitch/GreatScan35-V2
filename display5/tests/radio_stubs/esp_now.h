#pragma once
#include <cstdint>
#include <cstddef>
constexpr int ESP_OK=0,WIFI_IF_STA=0;
struct esp_now_recv_info_t {const uint8_t* src_addr;};
struct esp_now_peer_info_t {uint8_t peer_addr[6]={};int channel=0,ifidx=0;};
using Receive=void (*)(const esp_now_recv_info_t*,const uint8_t*,int);
extern Receive receiver;
int esp_now_send(const uint8_t*,const uint8_t*,size_t);
inline bool esp_now_is_peer_exist(const uint8_t*) {return true;}
inline int esp_now_add_peer(const esp_now_peer_info_t*) {return ESP_OK;}
inline int esp_now_init() {return ESP_OK;}
inline int esp_now_register_recv_cb(Receive callback) {receiver=callback;return ESP_OK;}
