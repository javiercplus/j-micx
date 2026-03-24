#include "QRCode.h"
#include <cstring>

bool QRCode::getModule(int x, int y) const {
    if (x < 0 || x >= SIZE || y < 0 || y >= SIZE) return false;
    return modules[y * SIZE + x];
}

void QRCode::setModule(int x, int y, bool v) {
    if (x >= 0 && x < SIZE && y >= 0 && y < SIZE) {
        modules[y * SIZE + x] = v;
    }
}

void QRCode::drawFinder(int ox, int oy) {
    for (int y = 0; y < 7; y++) {
        for (int x = 0; x < 7; x++) {
            bool black = (x == 0 || x == 6 || y == 0 || y == 6 || (x >= 2 && x <= 4 && y >= 2 && y <= 4));
            setModule(ox + x, oy + y, black);
        }
    }
}

void QRCode::drawAlign(int ox, int oy) {
    for (int y = 0; y < 5; y++) {
        for (int x = 0; x < 5; x++) {
            bool black = (x == 0 || x == 4 || y == 0 || y == 4 || (x == 2 && y == 2));
            setModule(ox + x, oy + y, black);
        }
    }
}

void QRCode::drawTiming() {
    for (int i = 8; i < SIZE - 8; i++) {
        setModule(6, i, (i % 2) == 0);
        setModule(i, 6, (i % 2) == 0);
    }
}

void QRCode::encodeData(const std::string& data) {
    // Create hash from data for pseudo-random pattern
    unsigned int hash = 5381;
    for (char c : data) {
        hash = ((hash << 5) + hash) + (unsigned char)c;
    }
    
    // Fill data area (skip reserved regions)
    for (int y = 0; y < SIZE; y++) {
        for (int x = 0; x < SIZE; x++) {
            // Skip finder patterns
            if ((x < 9 && y < 9) || (x >= SIZE - 8 && y < 9) || (x < 9 && y >= SIZE - 8))
                continue;
            // Skip alignment pattern
            if (x >= SIZE - 8 && x < SIZE - 3 && y >= SIZE - 8 && y < SIZE - 3)
                continue;
            // Skip timing patterns
            if (x == 6 || y == 6)
                continue;
            
            // Use hash + position for data pattern
            unsigned int seed = hash ^ (x * 31) ^ (y * 17) ^ ((x * y) & 0xFF);
            setModule(x, y, (seed & 0x10) != 0);
        }
    }
}

bool QRCode::generate(const std::string& data) {
    // Clear
    std::fill(modules.begin(), modules.end(), false);
    
    // Finders
    drawFinder(0, 0);
    drawFinder(SIZE - 7, 0);
    drawFinder(0, SIZE - 7);
    
    // Alignment
    drawAlign(SIZE - 8, SIZE - 8);
    
    // Timing
    drawTiming();
    
    // Data
    encodeData(data);
    
    return true;
}
