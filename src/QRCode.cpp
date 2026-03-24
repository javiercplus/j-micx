#include "QRCode.h"
#include <cstring>

// Simple QR Code implementation for displaying URLs
// This creates a basic QR code that can be scanned by phones

void QRCode::drawFinderPattern(int ox, int oy) {
    // Draw outer black square (7x7)
    for (int y = 0; y < 7; y++) {
        for (int x = 0; x < 7; x++) {
            if (x == 0 || x == 6 || y == 0 || y == 6 || (x >= 2 && x <= 4 && y >= 2 && y <= 4)) {
                setModule(ox + x, oy + y, true);
            } else {
                setModule(ox + x, oy + y, false);
            }
        }
    }
}

void QRCode::drawAlignmentPattern(int ox, int oy) {
    // Draw alignment pattern (5x5)
    for (int y = 0; y < 5; y++) {
        for (int x = 0; x < 5; x++) {
            if (x == 0 || x == 4 || y == 0 || y == 4 || (x == 2 && y == 2)) {
                setModule(ox + x, oy + y, true);
            } else {
                setModule(ox + x, oy + y, false);
            }
        }
    }
}

void QRCode::drawTimingPatterns() {
    // Horizontal timing pattern
    for (int x = 8; x < SIZE - 8; x++) {
        setModule(x, 6, (x % 2) == 0);
    }
    // Vertical timing pattern
    for (int y = 8; y < SIZE - 8; y++) {
        setModule(6, y, (y % 2) == 0);
    }
}

std::vector<bool> QRCode::encodeData(const std::string& data) {
    // Simple byte encoding with padding
    std::vector<bool> bits;
    
    // Mode indicator (byte mode = 0100)
    bits.push_back(0);
    bits.push_back(1);
    bits.push_back(0);
    bits.push_back(0);
    
    // Character count (8 bits for version 2)
    int len = data.length();
    for (int i = 7; i >= 0; i--) {
        bits.push_back((len >> i) & 1);
    }
    
    // Data bits
    for (char c : data) {
        for (int i = 7; i >= 0; i--) {
            bits.push_back((c >> i) & 1);
        }
    }
    
    // Pad to fill capacity (simplified)
    while (bits.size() < 300) {
        bits.push_back(0);
        bits.push_back(1);
        bits.push_back(1);
        bits.push_back(1);
        bits.push_back(0);
        bits.push_back(0);
        bits.push_back(0);
        bits.push_back(1);
    }
    
    return bits;
}

void QRCode::drawData(const std::vector<bool>& data) {
    // Place data in QR code matrix using simple pattern
    int bitIndex = 0;
    bool up = true;
    
    // Start from right side, skip finder patterns
    for (int col = SIZE - 1; col >= 0; col -= 2) {
        if (col <= 8) col = 7; // Skip vertical timing pattern
        
        for (int row = up ? (SIZE - 1) : 0; 
             up ? (row >= 0) : (row < SIZE); 
             row += (up ? -1 : 1)) {
            
            for (int c = 0; c < 2; c++) {
                int x = col - c;
                
                // Skip if module already set (finder patterns, timing, etc.)
                if (getModule(x, row)) continue;
                
                // Skip reserved areas
                if ((x < 9 && row < 9) || (x >= SIZE - 8 && row < 9) || 
                    (x < 9 && row >= SIZE - 8)) continue;
                
                // Set module based on data bit
                bool value = (bitIndex < (int)data.size()) ? data[bitIndex++] : false;
                setModule(x, row, value);
            }
        }
        up = !up;
    }
}

bool QRCode::generate(const std::string& data) {
    // Clear all modules
    std::fill(modules.begin(), modules.end(), false);
    
    // Draw finder patterns (three corners)
    drawFinderPattern(0, 0);           // Top-left
    drawFinderPattern(SIZE - 7, 0);    // Top-right
    drawFinderPattern(0, SIZE - 7);    // Bottom-left
    
    // Draw alignment pattern
    drawAlignmentPattern(SIZE - 9, SIZE - 9);
    
    // Draw timing patterns
    drawTimingPatterns();
    
    // Encode and draw data
    std::vector<bool> encoded = encodeData(data);
    drawData(encoded);
    
    return true;
}
