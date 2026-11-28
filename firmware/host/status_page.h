#pragma once
#include "graphics.h"
#include "vendor/qrcodegen/qrcodegen.h"

struct TankStatusPage {
    bool visible = false;
    void setAddress(const char *url, size_t length);
    void draw(const HqEngine &engine, const hq::Canvas &canvas) const;

private:
    static constexpr int maxQrVersion = 5;
    char address[65]{};
    uint8_t qr[qrcodegen_BUFFER_LEN_FOR_VERSION(maxQrVersion)]{};
    int qrSize = 0;
};
