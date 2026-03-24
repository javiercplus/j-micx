// Simple QR Code generator for displaying in terminal/GUI as text
// Uses a basic pattern based on input data hash

#ifndef QR_CODE_H
#define QR_CODE_H

#include <string>
#include <vector>

class QRCode {
public:
    static const int SIZE = 21; // QR code version 1 (21x21 modules)
    
    QRCode() : modules(SIZE * SIZE, false) {}
    
    // Generate QR code pattern from text data
    void generate(const std::string& data);
    
    // Check if a module is set
    bool getModule(int x, int y) const {
        if (x < 0 || x >= SIZE || y < 0 || y >= SIZE) return false;
        return modules[y * SIZE + x];
    }
    
    int getSize() const { return SIZE; }
    
    // Render as string (for terminal display)
    std::string render() const;
    
private:
    std::vector<bool> modules;
    
    void setModule(int x, int y, bool value) {
        if (x >= 0 && x < SIZE && y >= 0 && y < SIZE) {
            modules[y * SIZE + x] = value;
        }
    }
    
    void drawFinderPattern(int ox, int oy);
    void drawData(const std::string& data);
};

#endif // QR_CODE_H
