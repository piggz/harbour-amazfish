#include "fetchsleepsessionoperation.h"
#include "database.h"
#include "huami/huamifetcher.h"
#include "typeconversion.h"
#include "mibandservice.h"

FetchSleepSessionOperation::FetchSleepSessionOperation(HuamiFetcher *fetcher) : AbstractFetchOperation(fetcher, true)
{
    setLastSyncKey("device/lastSleepSessionTimeMillis");
}

void FetchSleepSessionOperation::start()
{
    setStartDate(lastActivitySync());

    m_fetcher->setNotifications(true, true);

    qDebug() << Q_FUNC_INFO << ": Last sync was " << startDateLocal();

    QByteArray rawDate = TypeConversion::dateTimeToBytes(startDateLocal(), 0, true);

    //Send log read configuration
    QByteArray cmd = QByteArray(1, MiBandService::COMMAND_ACTIVITY_DATA_START_DATE) + QByteArray(1, MiBandService::COMMAND_ACTIVITY_DATA_SLEEP_SESSION) + rawDate;
    m_fetcher->writeControl(cmd);
}

bool FetchSleepSessionOperation::processBufferedData()
{
    qDebug() << Q_FUNC_INFO << m_buffer.length() << (m_buffer.length() / 594);

    if (m_buffer.length() % 594 != 0) {
        qDebug() << "Unexpected length for sleep session data {}, not divisible by 594" << m_buffer.length();
        return false;
    }

    QDateTime timestamp;
    QList<Database::SleepSessionRecord> recs;

    for (int i = 0; i < m_buffer.length(); i+=594) {
        int offset = i;
        Database::SleepSessionRecord slp;

        uint32_t timestampSeconds = TypeConversion::toUint32(m_buffer, offset);
        qDebug() << Q_FUNC_INFO << timestampSeconds;
        slp.sleepSessionStart = QDateTime::fromMSecsSinceEpoch((qint64) timestampSeconds * 1000);
        //slp.sleepSessionStart.fromMSecsSinceEpoch(TypeConversion::toUint32(m_buffer, offset) * 1000);
        slp.timestampMidnight = QDateTime::fromMSecsSinceEpoch((qint64)TypeConversion::toUint32(m_buffer, offset) * 1000);
        offset += 2; //skip 2 bytes

        slp.sleepStart = QTime::fromMSecsSinceStartOfDay((int32_t)TypeConversion::toUint16(m_buffer, offset) * 1000);
        slp.sleepEnd = QTime::fromMSecsSinceStartOfDay((int32_t)TypeConversion::toUint16(m_buffer, offset) * 1000);

        offset = i + 0x15;
        slp.avgHr = TypeConversion::toUint8(m_buffer, offset);
        slp.score = TypeConversion::toUint8(m_buffer, offset);

        offset = i + 0x54;
        int numStages = TypeConversion::toUint8(m_buffer, offset);

        for (int j = 0; j < numStages; j++) {
            Database::SleepStage stg;
            // Each stage is 5b: start, end, type
            int stg_offset = 0x56 + (5 * j);
            stg.stageStart = QTime::fromMSecsSinceStartOfDay((int32_t)TypeConversion::toUint16(m_buffer, stg_offset) * 1000);
            stg.stageEnd = QTime::fromMSecsSinceStartOfDay((int32_t)TypeConversion::toUint16(m_buffer, stg_offset) * 1000);
            stg.type = TypeConversion::toUint8(m_buffer, stg_offset);
            slp.stages << stg;
        }

        offset = i + 0x024a;
        slp.remSleepDuration = TypeConversion::toUint16(m_buffer, offset);
        slp.lightSleepDuration = TypeConversion::toUint16(m_buffer, offset);
        slp.deepSleepDuration = TypeConversion::toUint16(m_buffer, offset);
        slp.awakeDuration = TypeConversion::toUint16(m_buffer, offset);

        qDebug() << slp;
        recs << slp;
    }

    return saveRecords(recs);
}

bool FetchSleepSessionOperation::saveRecords(QList<Database::SleepSessionRecord> recs)
{
    qDebug() << Q_FUNC_INFO <<  recs.length();

    QDate lastNewDay;
    if (!Database::storeSleepSessionRecords(recs)) {
        return false;
    }

    QDateTime lastTime;
    if (lastNewDay.isValid()) {
#if QT_VERSION < QT_VERSION_CHECK(5, 14, 0)
        lastTime = QDateTime(lastNewDay);
#else
        lastTime = lastNewDay.startOfDay();
#endif
    }
    saveLastActivitySync(lastTime.toMSecsSinceEpoch());
    return true;



}