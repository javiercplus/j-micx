#include "QRCode.h"

QRCode::QRCode() : qr(nullptr), size(0) {}

QRCode::~QRCode() {
    if (qr) QRcode_free(qr);
}

bool QRCode::generate(const std::string& data) {
    if (qr) QRcode_free(qr);
    
    // Generate QR code with error correction level L
    qr = QRcode_encodeString(data.c_str(), 0, QR_ECLEVEL_L, QR_MODE_8, 1);
    
    if (!qr) return false;
    size = qr->width;
    return true;
}

bool QRCode::getModule(int x, int y) const {
    if (!qr || x < 0 || x >= size || y < 0 || y >= size) return false;
    return qr->data[y * size + x] & 1;
}

int QRCode::getSize() const {
    return size;
}
