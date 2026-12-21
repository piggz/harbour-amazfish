#include "fetchsleepsessionoperation.h"
#include "database.h"
#include "huami/huamifetcher.h"
#include "mibandservice.h"
#include "typeconversion.h"

const int SLEEP_RECORD_LENGTH=594;

FetchSleepSessionOperation::FetchSleepSessionOperation(HuamiFetcher* fetcher)
    : AbstractFetchOperation(fetcher, true)
{
    setLastSyncKey("device/lastSleepSessionTimeMillis");
}

void FetchSleepSessionOperation::start()
{
    setStartDate(lastActivitySync());

    m_fetcher->setNotifications(true, true);

    qDebug() << Q_FUNC_INFO << ": Last sync was " << startDateLocal();

    QByteArray rawDate = TypeConversion::dateTimeToBytes(startDateLocal(), 0, true);

    // Send log read configuration
    QByteArray cmd = QByteArray(1, MiBandService::COMMAND_ACTIVITY_DATA_START_DATE) + QByteArray(1, MiBandService::COMMAND_ACTIVITY_DATA_SLEEP_SESSION) + rawDate;
    m_fetcher->writeControl(cmd);
}

bool FetchSleepSessionOperation::processBufferedData()
{
    qDebug() << Q_FUNC_INFO << m_buffer.length() << (m_buffer.length() / SLEEP_RECORD_LENGTH);

    if (m_buffer.length() % SLEEP_RECORD_LENGTH != 0) {
        qDebug() << "Unexpected length for sleep session data {}, not divisible by 594" << m_buffer.length();
        return false;
    }

    QVector<Database::SleepSessionRecord> recs;

    for (int i = 0; i < m_buffer.length(); i += SLEEP_RECORD_LENGTH) {
        int offset = i;
        Database::SleepSessionRecord slp;

        uint32_t timestampSeconds = TypeConversion::toUint32(m_buffer, offset);
        qDebug() << Q_FUNC_INFO << timestampSeconds;
        slp.sleepSessionStart = QDateTime::fromMSecsSinceEpoch((qint64)timestampSeconds * 1000);
        // slp.sleepSessionStart.fromMSecsSinceEpoch(TypeConversion::toUint32(m_buffer, offset) * 1000);
        slp.timestampMidnight = QDateTime::fromMSecsSinceEpoch((qint64)TypeConversion::toUint32(m_buffer, offset) * 1000);
        offset += 2; // skip 2 bytes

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
            int stg_offset = i + 0x56 + (5 * j);
            stg.stageStart = QTime::fromMSecsSinceStartOfDay((int32_t)TypeConversion::toUint16(m_buffer, stg_offset) * 1000);
            stg.stageEnd = QTime::fromMSecsSinceStartOfDay((int32_t)TypeConversion::toUint16(m_buffer, stg_offset) * 1000);
            stg.type = amazfishSleepType(TypeConversion::toUint8(m_buffer, stg_offset));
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

bool FetchSleepSessionOperation::saveRecords(QVector<Database::SleepSessionRecord> recs)
{
    qDebug() << Q_FUNC_INFO << recs.length();

    if (!Database::storeSleepSessionRecords(recs)) {
        return false;
    }

    QDateTime lastTime;
    if (!recs.isEmpty()) {
        lastTime = recs.last().sleepSessionStart;
    }
    saveLastActivitySync(lastTime.toMSecsSinceEpoch());
    return true;
}

ActivityKind::Type FetchSleepSessionOperation::amazfishSleepType(int huamiSleepType)
{
    switch (huamiSleepType) {
    case 4:
        return ActivityKind::LightSleep;
    case 5:
        return ActivityKind::DeepSleep;
    case 8:
        return ActivityKind::REMSleep;
    case 7:
        return ActivityKind::AwakeSleep;
    }
    return ActivityKind::SleepAny;
}
