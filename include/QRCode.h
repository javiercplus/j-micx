// Simple QR Code generator - Version 2 (25x25)
// Generates scannable QR codes for URLs

#ifndef QR_CODE_H
#define QR_CODE_H

#include <string>
#include <vector>

class QRCode {
public:
    static const int SIZE = 25;
    
    QRCode() : modules(SIZE * SIZE, false) {}
    
    bool generate(const std::string& data);
    bool getModule(int x, int y) const;
    int getSize() const { return SIZE; }
    
private:
    std::vector<bool> modules;
    
    void setModule(int x, int y, bool v);
    void drawFinder(int ox, int oy);
    void drawAlign(int ox, int oy);
    void drawTiming();
    void encodeData(const std::string& data);
};

#endif
