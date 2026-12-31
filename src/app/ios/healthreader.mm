// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Apple Health, on iPhone and iPad.

#include "healthreader.h"

#include <QPointer>

#import <HealthKit/HealthKit.h>

using basset::HealthRecords;

namespace {
// Everything that the queries bring in. They answer on threads of their own, so each
// answer is put in here on the main thread.
struct Answers
{
    HealthRecords records;
    NSError *error = nil;
};

HealthRecords::Moment moment(NSDate *date, HKSample *sample)
{
    // A record can say where it was made. Otherwise it is read on this device's clock.
    id name = sample.metadata[HKMetadataKeyTimeZone];
    NSTimeZone *zone = [name isKindOfClass:NSString.class] ? [NSTimeZone timeZoneWithName:name] : nil;
    if (!zone)
        zone = NSTimeZone.localTimeZone;
    return {std::int64_t(llround(date.timeIntervalSince1970 * 1000)), int([zone secondsFromGMTForDate:date] / 60)};
}

basset::Day dayOf(NSDate *date, NSCalendar *calendar)
{
    NSDateComponents *parts = [calendar components:NSCalendarUnitYear | NSCalendarUnitMonth | NSCalendarUnitDay
                                          fromDate:date];
    return basset::Day::from(int(parts.year), int(parts.month), int(parts.day)).value_or(basset::Day());
}

bool isAsleep(NSInteger value)
{
    return value != HKCategoryValueSleepAnalysisInBed && value != HKCategoryValueSleepAnalysisAwake;
}

class AppleHealth : public HealthReader
{
public:
    void start(Kinds kinds) override
    {
        NSMutableSet<HKObjectType *> *types = [NSMutableSet set];
        if (kinds.mood) {
            if (@available(iOS 18.0, *)) {
                [types addObject:HKObjectType.stateOfMindType];
            } else if (!kinds.sleep && !kinds.steps) {
                fail(tr("Reading mood from Apple Health needs iOS 18 or newer."));
                return;
            }
        }
        if (kinds.sleep)
            [types addObject:[HKObjectType categoryTypeForIdentifier:HKCategoryTypeIdentifierSleepAnalysis]];
        if (kinds.steps)
            [types addObject:[HKObjectType quantityTypeForIdentifier:HKQuantityTypeIdentifierStepCount]];
        if (types.count == 0) {
            fail(tr("Choose at least one thing to bring in."));
            return;
        }
        QPointer<AppleHealth> self(this);
        [m_store requestAuthorizationToShareTypes:nil readTypes:types completion:^(BOOL asked, NSError *error) {
            dispatch_async(dispatch_get_main_queue(), ^{
                if (!self)
                    return;
                if (asked)
                    self->query(kinds);
                else
                    self->fail(QString::fromNSString(error.localizedDescription ?: @""));
            });
        }];
    }

private:
    void fail(const QString &reason)
    {
        const QString error = reason.isEmpty() ? tr("Apple Health did not answer.") : reason;
        QMetaObject::invokeMethod(this, [this, error] { emit finished({}, error); }, Qt::QueuedConnection);
    }

    void query(Kinds kinds)
    {
        const auto answers = std::make_shared<Answers>();
        NSCalendar *calendar = [NSCalendar calendarWithIdentifier:NSCalendarIdentifierGregorian];
        NSDate *today = [calendar startOfDayForDate:NSDate.date];
        answers->records.today = dayOf(today, calendar);
        dispatch_group_t group = dispatch_group_create();

        if (kinds.mood) {
            if (@available(iOS 18.0, *)) {
                samples(HKObjectType.stateOfMindType, group, answers, ^(HKSample *sample) {
                    HKStateOfMind *mood = static_cast<HKStateOfMind *>(sample);
                    answers->records.moods.push_back({moment(mood.startDate, mood), mood.valence,
                                                      mood.kind == HKStateOfMindKindDailyMood});
                });
            }
        }
        if (kinds.sleep) {
            samples([HKObjectType categoryTypeForIdentifier:HKCategoryTypeIdentifierSleepAnalysis], group, answers,
                    ^(HKSample *sample) {
                if (isAsleep(static_cast<HKCategorySample *>(sample).value))
                    answers->records.sleep.push_back({moment(sample.startDate, sample), moment(sample.endDate, sample)});
            });
        }
        if (kinds.steps) {
            // Health adds these up itself, so that steps counted by both a watch and a
            // phone count once.
            NSDateComponents *oneDay = [[NSDateComponents alloc] init];
            oneDay.day = 1;
            HKStatisticsCollectionQuery *query = [[HKStatisticsCollectionQuery alloc]
                initWithQuantityType:[HKObjectType quantityTypeForIdentifier:HKQuantityTypeIdentifierStepCount]
                quantitySamplePredicate:nil
                options:HKStatisticsOptionCumulativeSum
                anchorDate:today
                intervalComponents:oneDay];
            dispatch_group_enter(group);
            query.initialResultsHandler = ^(HKStatisticsCollectionQuery *, HKStatisticsCollection *days, NSError *error) {
                dispatch_async(dispatch_get_main_queue(), ^{
                    for (HKStatistics *day in days.statistics) {
                        if (HKQuantity *sum = day.sumQuantity)
                            answers->records.steps.push_back({dayOf(day.startDate, calendar),
                                                              [sum doubleValueForUnit:HKUnit.countUnit]});
                    }
                    keepError(answers, error);
                    dispatch_group_leave(group);
                });
            };
            [m_store executeQuery:query];
        }

        QPointer<AppleHealth> self(this);
        dispatch_group_notify(group, dispatch_get_main_queue(), ^{
            if (!self)
                return;
            // Part of the records could look like all of them, so it is all or nothing.
            if (answers->error)
                self->fail(QString::fromNSString(answers->error.localizedDescription));
            else
                emit self->finished(answers->records, {});
        });
    }

    void samples(HKSampleType *type, dispatch_group_t group, const std::shared_ptr<Answers> &shared,
                 void (^take)(HKSample *))
    {
        const std::shared_ptr<Answers> answers = shared; // the block needs a copy of its own
        dispatch_group_enter(group);
        HKSampleQuery *query = [[HKSampleQuery alloc] initWithSampleType:type
                                                               predicate:nil
                                                                   limit:HKObjectQueryNoLimit
                                                         sortDescriptors:nil
                                                          resultsHandler:^(HKSampleQuery *, NSArray<HKSample *> *found,
                                                                           NSError *error) {
            dispatch_async(dispatch_get_main_queue(), ^{
                for (HKSample *sample in found)
                    take(sample);
                keepError(answers, error);
                dispatch_group_leave(group);
            });
        }];
        [m_store executeQuery:query];
    }

    static void keepError(const std::shared_ptr<Answers> &answers, NSError *error)
    {
        // A kind without records is an answer, not a problem.
        if (error && error.code != HKErrorNoData)
            answers->error = error;
    }

    HKHealthStore *m_store = [[HKHealthStore alloc] init];
};
}

std::unique_ptr<HealthReader> HealthReader::create()
{
    if (!HKHealthStore.isHealthDataAvailable)
        return nullptr;
    return std::make_unique<AppleHealth>();
}
