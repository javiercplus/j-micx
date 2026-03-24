// Proper QR Code generator following QR specification
// Generates scannable QR codes for URLs

#ifndef QR_CODE_H
#define QR_CODE_H

#include <string>
#include <vector>
#include <cstdint>

class QRCode {
public:
    static const int SIZE = 25; // Version 2 QR code (25x25)
    
    QRCode();
    
    // Generate QR code from text data (URLs, etc.)
    bool generate(const std::string& data);
    
    // Check if a module is set (black)
    bool getModule(int x, int y) const;
    
    int getSize() const { return SIZE; }
    
private:
    std::vector<bool> modules;
    std::vector<bool> isFunction; // Reserved areas
    
    void setModule(int x, int y, bool value);
    void setFunction(int x, int y, bool value);
    
    // QR code structure
    void setupPositionProbePattern(int x, int y);
    void setupPositionAdjustPattern();
    void setupTimingPattern();
    void setupTypeInfo(int typeInfo);
    void setupTypeNumber(int typeNumber);
    
    // Data encoding
    std::vector<uint8_t> createData(const std::string& data);
    void mapData(const std::vector<uint8_t>& data);
    
    // Error correction (simplified - using low level)
    int getECCLength() const { return 16; }
};

#endif // QR_CODE_H
