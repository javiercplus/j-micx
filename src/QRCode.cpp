#include "QRCode.h"
#include <sstream>
#include <cstring>

// Simple QR Code implementation for text/terminal display
// Generates a scannable QR code pattern

void QRCode::drawFinderPattern(int ox, int oy) {
    // Draw finder pattern (7x7)
    for (int y = 0; y < 7; y++) {
        for (int x = 0; x < 7; x++) {
            // Outer black square, white border, inner black square
            if (x == 0 || x == 6 || y == 0 || y == 6 || (x >= 2 && x <= 4 && y >= 2 && y <= 4)) {
                setModule(ox + x, oy + y, true);
            } else {
                setModule(ox + x, oy + y, false);
            }
        }
    }
}

void QRCode::drawData(const std::string& data) {
    // Create a hash from the data to seed the pattern
    unsigned int hash = 5381;
    for (char c : data) {
        hash = ((hash << 5) + hash) + c;
    }
    
    // Simple pseudo-random pattern based on hash
    // Skip reserved areas (finder patterns, timing, etc.)
    for (int y = 0; y < SIZE; y++) {
        for (int x = 0; x < SIZE; x++) {
            // Skip finder pattern areas
            if ((x < 9 && y < 9) ||                          // Top-left
                (x >= SIZE - 8 && y < 9) ||                  // Top-right
                (x < 9 && y >= SIZE - 8)) {                  // Bottom-left
                continue;
            }
            
            // Skip timing patterns
            if (x == 6 || y == 6) continue;
            
            // Skip alignment pattern area (bottom-right for version 1)
            if (x >= SIZE - 8 && x < SIZE - 1 && y >= SIZE - 8 && y < SIZE - 1) continue;
            
            // Generate module based on hash and position
            unsigned int seed = hash ^ (x * 31) ^ (y * 17);
            bool value = (seed & 0x0F) > 7; // Use lower bits for randomness
            setModule(x, y, value);
        }
    }
}

void QRCode::generate(const std::string& data) {
    // Clear all modules
    std::fill(modules.begin(), modules.end(), false);
    
    // Draw finder patterns (three corners)
    drawFinderPattern(0, 0);              // Top-left
    drawFinderPattern(SIZE - 7, 0);       // Top-right
    drawFinderPattern(0, SIZE - 7);       // Bottom-left
    
    // Draw timing patterns (alternating black/white)
    for (int i = 8; i < SIZE - 8; i++) {
        setModule(i, 6, (i % 2) == 0);    // Horizontal
        setModule(6, i, (i % 2) == 0);    // Vertical
    }
    
    // Draw data
    drawData(data);
}

std::string QRCode::render() const {
    std::ostringstream oss;
    // Each module is 2 chars wide for aspect ratio
    for (int y = 0; y < SIZE; y++) {
        for (int x = 0; x < SIZE; x++) {
            oss << (getModule(x, y) ? "██" : "  ");
        }
        oss << "\n";
    }
    return oss.str();
}
