
#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>

uint8_t receiverAddress[] = {
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF
};

void setup() {
    Serial.begin(115200);

    WiFi.mode(WIFI_STA);
    esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE);

    if (esp_now_init() != ESP_OK) {
        Serial.println("ESP-NOW initialization failed!");
        return;
    }

    esp_now_peer_info_t peer = {};
    memcpy(peer.peer_addr, receiverAddress, 6);
    peer.channel = 1;
    peer.ifidx = WIFI_IF_STA;

    if (esp_now_add_peer(&peer) != ESP_OK) {
        Serial.println("Failed to add peer!");
        return;
    }

    Serial.println("Controller ready!");
    Serial.println("Commands: f, b, l, r, s");
}

void loop() {

    if (Serial.available() > 0) {
        char command = Serial.read();

        if (command == '\n' || command == '\r') {
            return;
        }

        switch (command) {
            case 'f':
            case 'b':
            case 'l':
            case 'r':
            case 's':
                break;

            default:
                Serial.println("Invalid command!");
                return;
        }

        esp_err_t result = esp_now_send(
            receiverAddress,
            (uint8_t*)&command,
            sizeof(command)
        );

        if (result == ESP_OK) {
            Serial.print("Command queued: ");
            Serial.println(command);
        }
        else {
            Serial.println("ESP-NOW send failed!");
        }
    }
}
