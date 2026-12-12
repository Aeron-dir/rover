#pragma once

namespace Arm {

    bool begin();

    void setClaw(int position);
    void setArm(int position);

    void moveClaw(int amount);
    void moveArm(int amount);

    int getClawPosition();
    int getArmPosition();

    void park();
    void resetClaw();

    void enable();
    void hold();
    void update();
}
