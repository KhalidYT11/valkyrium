#pragma once

namespace Timer {
    void init();
    void wait_frame(); // Locks loop to exact 30.00 FPS (30 frames = 1.000s)
}
