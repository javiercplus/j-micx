// QR Code using libqrencode

#ifndef QR_CODE_H
#define QR_CODE_H

#include <string>
#include <vector>
#include <qrencode.h>

class QRCode {
public:
    QRCode();
    ~QRCode();
    bool generate(const std::string& data);
    bool getModule(int x, int y) const;
    int getSize() const;
    
private:
    QRcode* qr;
    int size;
};

#endif
