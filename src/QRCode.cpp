#include "QRCode.h"
#include <cstring>
#include <algorithm>

// QR Code Generator - Version 2 (25x25 modules)
// Supports byte encoding for URL data

QRCode::QRCode() : modules(SIZE * SIZE, false), isFunction(SIZE * SIZE, false) {}

bool QRCode::getModule(int x, int y) const {
    if (x < 0 || x >= SIZE || y < 0 || y >= SIZE) return false;
    return modules[y * SIZE + x];
}

void QRCode::setModule(int x, int y, bool value) {
    if (x >= 0 && x < SIZE && y >= 0 && y < SIZE && !isFunction[y * SIZE + x]) {
        modules[y * SIZE + x] = value;
    }
}

void QRCode::setFunction(int x, int y, bool value) {
    if (x >= 0 && x < SIZE && y >= 0 && y < SIZE) {
        isFunction[y * SIZE + x] = value;
        if (value) modules[y * SIZE + x] = true;
    }
}

void QRCode::setupPositionProbePattern(int x, int y) {
    // 7x7 finder pattern
    for (int dy = 0; dy < 7; dy++) {
        for (int dx = 0; dx < 7; dx++) {
            bool isBlack = false;
            // Outer black square
            if (dx == 0 || dx == 6 || dy == 0 || dy == 6) isBlack = true;
            // Inner black square
            else if (dx >= 2 && dx <= 4 && dy >= 2 && dy <= 4) isBlack = true;
            
            setFunction(x + dx, y + dy, isBlack);
        }
    }
}

void QRCode::setupPositionAdjustPattern() {
    // 5x5 alignment pattern for version 2
    int pos = SIZE - 8;
    for (int dy = 0; dy < 5; dy++) {
        for (int dx = 0; dx < 5; dx++) {
            bool isBlack = false;
            if (dx == 0 || dx == 4 || dy == 0 || dy == 4) isBlack = true;
            else if (dx == 2 && dy == 2) isBlack = true;
            
            setFunction(pos + dx, pos + dy, isBlack);
        }
    }
}

void QRCode::setupTimingPattern() {
    // Horizontal and vertical timing patterns (alternating)
    for (int i = 8; i < SIZE - 8; i++) {
        setFunction(6, i, (i % 2) == 0);
        setFunction(i, 6, (i % 2) == 0);
    }
}

void QRCode::setupTypeInfo(int typeInfo) {
    // Simplified - just set some format info
    // In a full implementation, this would encode error correction level and mask
}

void QRCode::setupTypeNumber(int typeNumber) {
    // Version info for version 2+
}

std::vector<uint8_t> QRCode::createData(const std::string& data) {
    std::vector<uint8_t> bits;
    
    // Mode indicator: byte mode = 0100 (4 bits)
    bits.push_back(0);
    bits.push_back(1);
    bits.push_back(0);
    bits.push_back(0);
    
    // Character count (8 bits for version 2)
    int len = data.length();
    for (int i = 7; i >= 0; i--) {
        bits.push_back((len >> i) & 1);
    }
    
    // Data bits (8 bits per character)
    for (char c : data) {
        for (int i = 7; i >= 0; i--) {
            bits.push_back((c >> i) & 1);
        }
    }
    
    // Pad to fill capacity (version 2-L = 300 bits approx)
    // Add terminator
    while (bits.size() % 8 != 0) bits.push_back(0);
    
    // Pad bytes: 11101100, 00010001
    uint8_t pads[] = {0xEC, 0x11};
    int padIdx = 0;
    while (bits.size() < 280) { // Version 2-L capacity
        for (int i = 7; i >= 0; i--) {
            bits.push_back((pads[padIdx] >> i) & 1);
        }
        padIdx = 1 - padIdx;
    }
    
    // Convert bits to bytes
    std::vector<uint8_t> bytes;
    for (size_t i = 0; i < bits.size(); i += 8) {
        uint8_t byte = 0;
        for (int j = 0; j < 8 && i + j < bits.size(); j++) {
            byte = (byte << 1) | bits[i + j];
        }
        bytes.push_back(byte);
    }
    
    return bytes;
}

void QRCode::mapData(const std::vector<uint8_t>& data) {
    int bitIndex = 0;
    bool up = true;
    
    // Place data in modules using standard QR pattern
    // Start from bottom right, go up in 2-module wide columns
    for (int col = SIZE - 1; col >= 0; col -= 2) {
        if (col <= 6) col = 5; // Skip vertical timing pattern
        
        for (int row = up ? (SIZE - 1) : 0; 
             up ? (row >= 0) : (row < SIZE); 
             row += (up ? -1 : 1)) {
            
            for (int c = 0; c < 2; c++) {
                int x = col - c;
                
                // Skip function modules
                if (isFunction[row * SIZE + x]) continue;
                
                // Get data bit
                bool value = false;
                if (bitIndex < (int)data.size() * 8) {
                    int byteIdx = bitIndex / 8;
                    int bitIdx = 7 - (bitIndex % 8);
                    value = (data[byteIdx] >> bitIdx) & 1;
                }
                bitIndex++;
                
                setModule(x, row, value);
            }
        }
        up = !up;
    }
}

bool QRCode::generate(const std::string& data) {
    // Clear all modules
    std::fill(modules.begin(), modules.end(), false);
    std::fill(isFunction.begin(), isFunction.end(), false);
    
    // 1. Add finder patterns (three corners)
    setupPositionProbePattern(0, 0);           // Top-left
    setupPositionProbePattern(SIZE - 7, 0);    // Top-right
    setupPositionProbePattern(0, SIZE - 7);    // Bottom-left
    
    // 2. Add alignment pattern
    setupPositionAdjustPattern();
    
    // 3. Add timing patterns
    setupTimingPattern();
    
    // 4. Reserve format info areas
    setupTypeInfo(0);
    setupTypeNumber(0);
    
    // 5. Create and map data
    std::vector<uint8_t> encoded = createData(data);
    mapData(encoded);
    
    return true;
}
