// Simple QR Code generator for displaying in ImGui
// Based on public domain QR code generation algorithm
// This is a minimal implementation for displaying URLs

#ifndef QR_CODE_H
#define QR_CODE_H

#include <vector>
#include <string>
#include <cstdint>

class QRCode {
public:
    static const int SIZE = 25; // QR code version 2 (25x25 modules)
    
    QRCode() : modules(SIZE * SIZE, false) {}
    
    // Generate QR code from text data
    bool generate(const std::string& data);
    
    // Check if a module is set
    bool getModule(int x, int y) const {
        if (x < 0 || x >= SIZE || y < 0 || y >= SIZE) return false;
        return modules[y * SIZE + x];
    }
    
    int getSize() const { return SIZE; }
    
private:
    std::vector<bool> modules;
    
    void setModule(int x, int y, bool value) {
        if (x >= 0 && x < SIZE && y >= 0 && y < SIZE) {
            modules[y * SIZE + x] = value;
        }
    }
    
    void drawFinderPattern(int ox, int oy);
    void drawAlignmentPattern(int ox, int oy);
    void drawTimingPatterns();
    void drawData(const std::vector<bool>& data);
    
    // Simple encoding - encode bytes directly
    std::vector<bool> encodeData(const std::string& data);
};

#endif // QR_CODE_H
