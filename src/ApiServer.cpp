#include "ApiServer.h"
#include <ESPmDNS.h>

#include <cmath>
#include <cstdio>

float ApiServer::NormalizeAngle(float value) {
    float wrapped = fmodf(value, 360.0f);
    if (wrapped < 0.0f)
        wrapped += 360.0f;
    float snapped = roundf(wrapped / 15.0f) * 15.0f;
    if (snapped >= 360.0f)
        snapped -= 360.0f;
    return snapped;
}

void ApiServer::HandleVitruve() {
    limbCommand_.manualMode = true;

    if (server.hasArg("left-arm"))
        limbCommand_.leftArm = NormalizeAngle(server.arg("left-arm").toFloat());
    if (server.hasArg("right-arm"))
        limbCommand_.rightArm = NormalizeAngle(server.arg("right-arm").toFloat());
    if (server.hasArg("left-leg"))
        limbCommand_.leftLeg = NormalizeAngle(server.arg("left-leg").toFloat());
    if (server.hasArg("right-leg"))
        limbCommand_.rightLeg = NormalizeAngle(server.arg("right-leg").toFloat());

    char body[160];
    snprintf(body, sizeof(body),
             "{\"left-arm\":%.0f,\"right-arm\":%.0f,\"left-leg\":%.0f,\"right-leg\":%.0f}",
             limbCommand_.leftArm, limbCommand_.rightArm,
             limbCommand_.leftLeg, limbCommand_.rightLeg);
    server.send(200, "application/json", body);
}

void ApiServer::Initialise() {
    if (!MDNS.begin("vitruve")) {
        Serial.println("[WARN] Failed to start mDNS. Continuing without mDNS...");
    }

    server.on("/health", HTTP_GET, [this]() {
        server.send(200, "application/json", "{\"health\":\"ok\"}");
    });

    server.on("/vitruve", HTTP_POST, [this]() { HandleVitruve(); });

    server.begin();
}

void ApiServer::HandleClient() {
    server.handleClient();
}
