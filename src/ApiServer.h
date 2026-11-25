#pragma once

#include <WebServer.h>

class ApiServer {
public:
    // Latest limb positions configured through POST /vitruve.
    // Once manualMode is true, the caller owns the limb angles.
    struct LimbCommand {
        bool manualMode = false;
        float leftArm = 0.0f;
        float rightArm = 0.0f;
        float leftLeg = 0.0f;
        float rightLeg = 0.0f;
    };

private:
    WebServer server;
    LimbCommand limbCommand_;

    void HandleVitruve();
    static float NormalizeAngle(float value);

public:
    ApiServer() : server(4040) {}
    explicit ApiServer(int port) : server(port) {}

    void Initialise();
    void HandleClient();
    const LimbCommand& GetLimbCommand() const { return limbCommand_; }
};
