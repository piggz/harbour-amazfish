#include "garminfirmwareinfo.h"

#include <QDebug>

GarminFirmwareInfo::GarminFirmwareInfo(const QByteArray &bytes, const QString &path)
{
    m_bytes = bytes;
    m_fileName = path;
    // A .prg starts with its header section, magic d0 00 d0 0d.
    static const QByteArray prgMagic = QByteArray::fromHex("d000d0");
    if (m_bytes.startsWith(prgMagic)) {
        m_type = ConnectIQApp;
        // Short: the page shows the file name above, and a long line is cut off.
        m_version = QObject::tr("Connect IQ app (%1 kB)").arg((m_bytes.size() + 1023) / 1024);
    } else {
        m_type = Invalid;
    }
    qDebug() << Q_FUNC_INFO << m_type << m_bytes.size();
}

bool GarminFirmwareInfo::supportedOnDevice(const QString &device) const
{
    // A .prg is built for one watch model, but the file does not name the model the way the
    // paired name does, so the model is not checked here.
    Q_UNUSED(device);
    return m_type == ConnectIQApp;
}
