// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Apple Health, on iPhone and iPad.

#include "healthreader.h"

#include <QPointer>

#import <HealthKit/HealthKit.h>

// Older versions of Xcode do not know about medications.
#if defined(__IPHONE_26_0) && __IPHONE_OS_VERSION_MAX_ALLOWED >= __IPHONE_26_0
#define BASSET_HAS_MEDICATIONS
#endif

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

// The words that HealthRecords::Asleep has for them.
const char *stageOf(NSInteger value)
{
    switch (value) {
    case HKCategoryValueSleepAnalysisInBed:
        return "in bed";
    case HKCategoryValueSleepAnalysisAwake:
        return "awake";
    case HKCategoryValueSleepAnalysisAsleepCore:
        return "core";
    case HKCategoryValueSleepAnalysisAsleepDeep:
        return "deep";
    case HKCategoryValueSleepAnalysisAsleepREM:
        return "REM";
    default:
        return "asleep";
    }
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
            } else if (!kinds.sleep && !kinds.steps && !kinds.medications) {
                fail(tr("Reading mood from Apple Health needs iOS 18 or newer."));
                return;
            }
        }
        if (kinds.sleep)
            [types addObject:[HKObjectType categoryTypeForIdentifier:HKCategoryTypeIdentifierSleepAnalysis]];
        if (kinds.steps)
            [types addObject:[HKObjectType quantityTypeForIdentifier:HKQuantityTypeIdentifierStepCount]];
        if (types.count == 0 && kinds.medications) {
            askForMedications(kinds);
            return;
        }
        if (types.count == 0) {
            fail(tr("Choose at least one thing to bring in."));
            return;
        }
        QPointer<AppleHealth> self(this);
        [m_store requestAuthorizationToShareTypes:nil readTypes:types completion:^(BOOL asked, NSError *error) {
            dispatch_async(dispatch_get_main_queue(), ^{
                if (!self)
                    return;
                if (asked && kinds.medications)
                    self->askForMedications(kinds);
                else if (asked)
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

    // The user picks the medications one by one, so Health has a question of its own for them.
    void askForMedications(Kinds kinds)
    {
#ifdef BASSET_HAS_MEDICATIONS
        if (@available(iOS 26.0, *)) {
            QPointer<AppleHealth> self(this);
            [m_store requestPerObjectReadAuthorizationForType:HKObjectType.userAnnotatedMedicationType
                                                    predicate:nil
                                                   completion:^(BOOL asked, NSError *error) {
                dispatch_async(dispatch_get_main_queue(), ^{
                    if (!self)
                        return;
                    if (asked)
                        self->query(kinds);
                    else
                        self->fail(QString::fromNSString(error.localizedDescription ?: @""));
                });
            }];
            return;
        }
#endif
        fail(tr("Reading medications from Apple Health needs iOS or iPadOS 26 or newer. Switch off Medications to "
                "bring in the rest."));
    }

    // The hours start at the same moments wherever the device is, so that they can be compared
    // with those of an earlier look.
    void stepHours(dispatch_group_t group, const std::shared_ptr<Answers> &shared)
    {
        const std::shared_ptr<Answers> answers = shared; // the block needs a copy of its own
        NSDateComponents *oneHour = [[NSDateComponents alloc] init];
        oneHour.hour = 1;
        HKStatisticsCollectionQuery *query = [[HKStatisticsCollectionQuery alloc]
            initWithQuantityType:[HKObjectType quantityTypeForIdentifier:HKQuantityTypeIdentifierStepCount]
            quantitySamplePredicate:nil
            options:HKStatisticsOptionCumulativeSum
            anchorDate:[NSDate dateWithTimeIntervalSince1970:0]
            intervalComponents:oneHour];
        dispatch_group_enter(group);
        query.initialResultsHandler = ^(HKStatisticsCollectionQuery *, HKStatisticsCollection *hours, NSError *error) {
            dispatch_async(dispatch_get_main_queue(), ^{
                for (HKStatistics *hour in hours.statistics) {
                    if (HKQuantity *sum = hour.sumQuantity)
                        answers->records.stepHours.push_back({moment(hour.startDate, nil),
                                                              [sum doubleValueForUnit:HKUnit.countUnit]});
                }
                keepError(answers, error);
                dispatch_group_leave(group);
            });
        };
        [m_store executeQuery:query];
    }

#ifdef BASSET_HAS_MEDICATIONS
    // A dose only has the code of its medication, so the names come first.
    API_AVAILABLE(ios(26.0))
    void medications(dispatch_group_t group, const std::shared_ptr<Answers> &shared)
    {
        const std::shared_ptr<Answers> answers = shared; // the block needs a copy of its own
        NSMutableArray<HKUserAnnotatedMedication *> *all = [NSMutableArray array];
        QPointer<AppleHealth> self(this);
        dispatch_group_enter(group);
        HKUserAnnotatedMedicationQuery *query = [[HKUserAnnotatedMedicationQuery alloc]
            initWithPredicate:nil
                        limit:HKObjectQueryNoLimit
               resultsHandler:^(HKUserAnnotatedMedicationQuery *, HKUserAnnotatedMedication *found, BOOL done,
                                NSError *error) {
            // This is called once for each medication.
            dispatch_async(dispatch_get_main_queue(), ^{
                if (found)
                    [all addObject:found];
                keepError(answers, error);
                if (!done && !error)
                    return;
                if (self && !error)
                    self->doses(all, group, answers);
                dispatch_group_leave(group);
            });
        }];
        [m_store executeQuery:query];
    }

    API_AVAILABLE(ios(26.0))
    void doses(NSArray<HKUserAnnotatedMedication *> *medications, dispatch_group_t group,
               const std::shared_ptr<Answers> &shared)
    {
        const std::shared_ptr<Answers> answers = shared;
        samples(HKObjectType.medicationDoseEventType, group, answers, ^(HKSample *sample) {
            HKMedicationDoseEvent *dose = static_cast<HKMedicationDoseEvent *>(sample);
            // Any other status means that the user never marked it.
            const bool skipped = dose.logStatus == HKMedicationDoseEventLogStatusSkipped;
            if (!skipped && dose.logStatus != HKMedicationDoseEventLogStatusTaken)
                return;
            for (HKUserAnnotatedMedication *medication in medications) {
                if ([medication.medication.identifier isEqual:dose.medicationConceptIdentifier]) {
                    answers->records.doses.push_back({moment(dose.startDate, dose),
                                                      medication.medication.displayText.UTF8String ?: "",
                                                      dose.doseQuantity ? dose.doseQuantity.doubleValue : 1, skipped});
                    return;
                }
            }
        });
    }
#endif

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
                    id name = mood.metadata[HKMetadataKeySyncIdentifier];
                    answers->records.moods.push_back({moment(mood.startDate, mood), mood.valence,
                                                      mood.kind == HKStateOfMindKindDailyMood,
                                                      [name isKindOfClass:NSString.class] ? [name UTF8String] : ""});
                });
            }
        }
        if (kinds.sleep) {
            samples([HKObjectType categoryTypeForIdentifier:HKCategoryTypeIdentifierSleepAnalysis], group, answers,
                    ^(HKSample *sample) {
                answers->records.sleep.push_back({moment(sample.startDate, sample), moment(sample.endDate, sample),
                                                  stageOf(static_cast<HKCategorySample *>(sample).value)});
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
            stepHours(group, answers);
        }

#ifdef BASSET_HAS_MEDICATIONS
        if (kinds.medications) {
            if (@available(iOS 26.0, *))
                medications(group, answers);
        }
#endif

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
