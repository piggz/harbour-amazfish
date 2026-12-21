#ifndef FETCHSLEEPSESSIONOPERATION_H
#define FETCHSLEEPSESSIONOPERATION_H

#include "database.h"
#include <abstractfetchoperation.h>

class FetchSleepSessionOperation : public AbstractFetchOperation {
public:
    FetchSleepSessionOperation(HuamiFetcher* fetcher);

    void start() override;

private:
    bool processBufferedData() override;
    bool saveRecords(QVector<Database::SleepSessionRecord> recs);

    static ActivityKind::Type amazfishSleepType(int huamiSleepType);
};

#endif // FETCHSLEEPSESSIONOPERATION_H
