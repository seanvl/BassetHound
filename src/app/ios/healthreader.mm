// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Apple Health, on iPhone and iPad.

#include "healthreader.h"

#include <QPointer>

#import <HealthKit/HealthKit.h>
#import <UIKit/UIKit.h>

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
    bool needsMedications = false; // Health did not answer which ones the app may read
    bool noMedications = false; // and then gave none
    int count = 0; // how many answers came in
    NSCountedSet<NSString *> *waiting = [NSCountedSet set]; // what has not been answered yet
    NSMutableArray<HKQuery *> *queries = [NSMutableArray array];
};

// Health sometimes never answers. Nothing here waits longer than this, in seconds.
constexpr int ForPanelToClose = 5;
constexpr int ForMedicationList = 10;
constexpr int ForQuestion = 180; // while no panel is open, as the user may take long to choose
constexpr int BetweenLooks = 5; // whether the question was answered without Health saying so
constexpr int ForRecords = 60; // since the last answer
constexpr int ForPlans = 20; // the rest can do without them

void after(double seconds, dispatch_block_t then)
{
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, int64_t(seconds * NSEC_PER_SEC)), dispatch_get_main_queue(), then);
}

// Whether something is in front of the app, such as a question from Health. Another one
// that comes up in the meantime can get lost.
bool isCovered()
{
    bool isActive = false;
    for (UIScene *scene in UIApplication.sharedApplication.connectedScenes) {
        if (![scene isKindOfClass:UIWindowScene.class])
            continue;
        isActive = isActive || scene.activationState == UISceneActivationStateForegroundActive;
        for (UIWindow *window in static_cast<UIWindowScene *>(scene).windows) {
            if (window.rootViewController.presentedViewController)
                return true;
        }
    }
    return !isActive;
}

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

#ifdef BASSET_HAS_MEDICATIONS
API_AVAILABLE(ios(26.0))
std::string nameOf(HKUserAnnotatedMedication *medication)
{
    return medication.medication.displayText.UTF8String ?: "";
}

// A dose only has the code of its medication.
API_AVAILABLE(ios(26.0))
HKUserAnnotatedMedication *medicationOf(HKMedicationDoseEvent *dose, NSArray<HKUserAnnotatedMedication *> *medications)
{
    for (HKUserAnnotatedMedication *medication in medications) {
        if ([medication.medication.identifier isEqual:dose.medicationConceptIdentifier])
            return medication;
    }
    return nil;
}
#endif

class AppleHealth : public HealthReader
{
public:
    void start(Kinds kinds) override
    {
        ++m_run;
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
            lookForMedications(kinds);
            return;
        }
        if (types.count == 0) {
            fail(tr("Choose at least one thing to bring in."));
            return;
        }
        // A question of Health that comes right after another one can get lost, even if the
        // first had nothing to show. So ask only when there is something to ask.
        QPointer<AppleHealth> self(this);
        const int run = m_run;
        const auto isAnswered = std::make_shared<bool>(false);
        giveUp(run, isAnswered, ForQuestion);
        [m_store getRequestStatusForAuthorizationToShareTypes:[NSSet set] readTypes:types
                                                   completion:^(HKAuthorizationRequestStatus status, NSError *) {
            dispatch_async(dispatch_get_main_queue(), ^{
                if (!self || self->m_run != run)
                    return;
                if (status != HKAuthorizationRequestStatusUnnecessary) {
                    self->ask(types, kinds, isAnswered);
                    return;
                }
                *isAnswered = true;
                self->readAll(kinds);
            });
        }];
    }

private:
    void fail(const QString &reason)
    {
        const QString error = reason.isEmpty() ? tr("Apple Health did not answer.") : reason;
        QMetaObject::invokeMethod(this, [this, error] { emit finished({}, error); }, Qt::QueuedConnection);
    }

    // Ends the wait for the first question. An open panel can stay as long as the user likes.
    void giveUp(int run, const std::shared_ptr<bool> &answered, int patience)
    {
        const std::shared_ptr<bool> isAnswered = answered; // the block needs a copy of its own
        QPointer<AppleHealth> self(this);
        after(BetweenLooks, ^{
            if (*isAnswered || !self || self->m_run != run)
                return;
            if (patience > 0) {
                self->giveUp(run, isAnswered, isCovered() ? ForQuestion : patience - BetweenLooks);
                return;
            }
            ++self->m_run; // an answer after this is too late
            self->fail(tr("Apple Health did not answer whether the app may read your data. Close the app, open it "
                          "again, and try once more."));
        });
    }

    void ask(NSSet<HKObjectType *> *types, Kinds kinds, const std::shared_ptr<bool> &answered)
    {
        const std::shared_ptr<bool> isAnswered = answered; // the block needs a copy of its own
        QPointer<AppleHealth> self(this);
        const int run = m_run;
        [m_store requestAuthorizationToShareTypes:nil readTypes:types completion:^(BOOL asked, NSError *error) {
            dispatch_async(dispatch_get_main_queue(), ^{
                if (!self || self->m_run != run)
                    return;
                *isAnswered = true;
                if (asked)
                    self->readAll(kinds);
                else
                    self->fail(QString::fromNSString(error.localizedDescription ?: @""));
            });
        }];
    }

    void readAll(Kinds kinds)
    {
        if (kinds.medications)
            lookForMedications(kinds);
        else
            query(kinds);
    }

    // The user picks the medications one by one, so Health has a question of its own for them.
    // When the app may read some already, there is nothing to ask: Health itself offers to
    // share a new one.
    void lookForMedications(Kinds kinds)
    {
#ifdef BASSET_HAS_MEDICATIONS
        if (@available(iOS 26.0, *)) {
            QPointer<AppleHealth> self(this);
            const int run = m_run;
            __block bool isOver = false;
            const auto next = ^(bool found) {
                if (isOver || !self || self->m_run != run)
                    return;
                isOver = true;
                if (found)
                    self->query(kinds);
                else
                    self->askForMedications(kinds, ForPanelToClose);
            };
            HKUserAnnotatedMedicationQuery *query = [[HKUserAnnotatedMedicationQuery alloc]
                initWithPredicate:nil
                            limit:1
                   resultsHandler:^(HKUserAnnotatedMedicationQuery *, HKUserAnnotatedMedication *found, BOOL done,
                                    NSError *error) {
                dispatch_async(dispatch_get_main_queue(), ^{
                    if (found || done || error)
                        next(found != nil);
                });
            }];
            [m_store executeQuery:query];
            after(ForMedicationList, ^{ next(false); });
            return;
        }
#endif
        fail(tr("Reading medications from Apple Health needs iOS or iPadOS 26 or newer. Switch off Medications to "
                "bring in the rest."));
    }

#ifdef BASSET_HAS_MEDICATIONS
    API_AVAILABLE(ios(26.0))
    void askForMedications(Kinds kinds, double patience)
    {
        QPointer<AppleHealth> self(this);
        const int run = m_run;
        // The panel of the question before this one may still be closing.
        if (isCovered() && patience > 0) {
            after(0.25, ^{
                if (self && self->m_run == run)
                    self->askForMedications(kinds, patience - 0.25);
            });
            return;
        }
        const auto isAnswered = std::make_shared<bool>(false);
        // A panel that just closed gets a moment.
        after(0.5, ^{
            if (!self || self->m_run != run)
                return;
            self->showMedicationList(kinds, isAnswered, true);
            self->waitForChoice(kinds, run, isAnswered, ForQuestion);
            // Without a panel by now, the question got lost.
            after(BetweenLooks + 1, ^{
                if (!*isAnswered && self && self->m_run == run && !isCovered())
                    self->showMedicationList(kinds, isAnswered, false);
            });
        });
    }

    API_AVAILABLE(ios(26.0))
    void showMedicationList(Kinds kinds, const std::shared_ptr<bool> &answered, bool isFirst)
    {
        const std::shared_ptr<bool> isAnswered = answered; // the block needs a copy of its own
        QPointer<AppleHealth> self(this);
        const int run = m_run;
        [m_store requestPerObjectReadAuthorizationForType:HKObjectType.userAnnotatedMedicationType
                                                predicate:nil
                                               completion:^(BOOL asked, NSError *error) {
            dispatch_async(dispatch_get_main_queue(), ^{
                // Health may refuse a second question while the first is still open.
                if (*isAnswered || !self || self->m_run != run || (!asked && !isFirst))
                    return;
                *isAnswered = true;
                if (asked)
                    self->query(kinds);
                else
                    self->fail(QString::fromNSString(error.localizedDescription ?: @""));
            });
        }];
    }

    // Health may not say that the user is done. Medications that can be read show it too.
    API_AVAILABLE(ios(26.0))
    void waitForChoice(Kinds kinds, int run, const std::shared_ptr<bool> &answered, int patience)
    {
        const std::shared_ptr<bool> isAnswered = answered; // the block needs a copy of its own
        QPointer<AppleHealth> self(this);
        after(BetweenLooks, ^{
            if (*isAnswered || !self || self->m_run != run)
                return;
            if (isCovered()) {
                self->waitForChoice(kinds, run, isAnswered, ForQuestion);
                return;
            }
            if (patience <= 0) {
                *isAnswered = true;
                self->query(kinds, false);
                return;
            }
            HKUserAnnotatedMedicationQuery *look = [[HKUserAnnotatedMedicationQuery alloc]
                initWithPredicate:nil
                            limit:1
                   resultsHandler:^(HKUserAnnotatedMedicationQuery *, HKUserAnnotatedMedication *found, BOOL, NSError *) {
                dispatch_async(dispatch_get_main_queue(), ^{
                    if (!found || *isAnswered || !self || self->m_run != run)
                        return;
                    *isAnswered = true;
                    self->query(kinds);
                });
            }];
            [self->m_store executeQuery:look];
            self->waitForChoice(kinds, run, isAnswered, patience - BetweenLooks);
        });
    }
#endif

    void run(HKQuery *query, NSString *what, dispatch_group_t group, const std::shared_ptr<Answers> &answers)
    {
        dispatch_group_enter(group);
        [answers->waiting addObject:what];
        [answers->queries addObject:query];
        [m_store executeQuery:query];
    }

    static void answered(NSString *what, dispatch_group_t group, const std::shared_ptr<Answers> &answers, NSError *error)
    {
        keepError(answers, error);
        ++answers->count;
        [answers->waiting removeObject:what];
        dispatch_group_leave(group);
    }

    // Gives up when nothing has come in for a while, and says what was missing.
    void watch(const std::shared_ptr<Answers> &shared, int run, int count)
    {
        const std::shared_ptr<Answers> answers = shared; // the block needs a copy of its own
        QPointer<AppleHealth> self(this);
        after(ForRecords, ^{
            if (!self || self->m_run != run || answers->waiting.count == 0)
                return;
            if (answers->count != count) {
                self->watch(answers, run, answers->count);
                return;
            }
            for (HKQuery *query in answers->queries)
                [self->m_store stopQuery:query];
            ++self->m_run; // whatever still comes in is too late
            NSArray<NSString *> *names = [answers->waiting.allObjects sortedArrayUsingSelector:@selector(compare:)];
            self->fail(tr("Apple Health did not answer about: %1. Try again, or leave that out when you import.")
                           .arg(QString::fromNSString([names componentsJoinedByString:@", "])));
        });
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
        NSString *what = tr("steps").toNSString();
        query.initialResultsHandler = ^(HKStatisticsCollectionQuery *, HKStatisticsCollection *hours, NSError *error) {
            dispatch_async(dispatch_get_main_queue(), ^{
                for (HKStatistics *hour in hours.statistics) {
                    if (HKQuantity *sum = hour.sumQuantity)
                        answers->records.stepHours.push_back({moment(hour.startDate, nil),
                                                              [sum doubleValueForUnit:HKUnit.countUnit]});
                }
                answered(what, group, answers, error);
            });
        };
        run(query, what, group, answers);
    }

#ifdef BASSET_HAS_MEDICATIONS
    // A dose only has the code of its medication, so the names come first.
    API_AVAILABLE(ios(26.0))
    void medications(dispatch_group_t group, const std::shared_ptr<Answers> &shared)
    {
        const std::shared_ptr<Answers> answers = shared; // the block needs a copy of its own
        NSMutableArray<HKUserAnnotatedMedication *> *all = [NSMutableArray array];
        NSString *what = tr("the list of medications").toNSString();
        __block bool isOver = false;
        QPointer<AppleHealth> self(this);
        HKUserAnnotatedMedicationQuery *query = [[HKUserAnnotatedMedicationQuery alloc]
            initWithPredicate:nil
                        limit:HKObjectQueryNoLimit
               resultsHandler:^(HKUserAnnotatedMedicationQuery *, HKUserAnnotatedMedication *found, BOOL done,
                                NSError *error) {
            // This is called once for each medication.
            dispatch_async(dispatch_get_main_queue(), ^{
                if (isOver)
                    return;
                if (found)
                    [all addObject:found];
                if (!done && !error)
                    return;
                isOver = true;
                if (self && !error && all.count > 0) {
                    for (HKUserAnnotatedMedication *medication in all)
                        answers->records.medications.push_back({nameOf(medication), bool(medication.isArchived)});
                    self->doses(all, group, answers);
                    self->plans(all, group, answers);
                }
                if (!error && all.count == 0 && answers->needsMedications)
                    answers->noMedications = true;
                answered(what, group, answers, error);
            });
        }];
        run(query, what, group, answers);
    }

    API_AVAILABLE(ios(26.0))
    void doses(NSArray<HKUserAnnotatedMedication *> *medications, dispatch_group_t group,
               const std::shared_ptr<Answers> &shared)
    {
        const std::shared_ptr<Answers> answers = shared;
        // Any other status means that the user never marked it. Health keeps one of those for
        // each reminder, so there can be many.
        NSPredicate *marked = [HKQuery predicateForMedicationDoseEventWithStatuses:
            [NSSet setWithObjects:@(HKMedicationDoseEventLogStatusTaken), @(HKMedicationDoseEventLogStatusSkipped), nil]];
        samples(HKObjectType.medicationDoseEventType, marked, tr("doses of medications"), group, answers,
                ^(HKSample *sample) {
            HKMedicationDoseEvent *dose = static_cast<HKMedicationDoseEvent *>(sample);
            const bool skipped = dose.logStatus == HKMedicationDoseEventLogStatusSkipped;
            if (!skipped && dose.logStatus != HKMedicationDoseEventLogStatusTaken)
                return;
            if (HKUserAnnotatedMedication *medication = medicationOf(dose, medications)) {
                HealthRecords::Dose record{moment(dose.startDate, dose), nameOf(medication),
                                           dose.doseQuantity ? dose.doseQuantity.doubleValue : 1, skipped};
                if (dose.scheduledDate)
                    record.due = moment(dose.scheduledDate, dose);
                record.asNeeded = dose.scheduleType == HKMedicationDoseEventScheduleTypeAsNeeded;
                answers->records.doses.push_back(record);
            }
        });
    }

    // When the doses that the user never marked were due. Without an answer, the rest is still
    // right, so this neither fails nor holds up the others for long.
    API_AVAILABLE(ios(26.0))
    void plans(NSArray<HKUserAnnotatedMedication *> *medications, dispatch_group_t group,
               const std::shared_ptr<Answers> &shared)
    {
        const std::shared_ptr<Answers> answers = shared; // the block needs a copy of its own
        NSPredicate *unmarked = [HKQuery predicateForMedicationDoseEventWithStatuses:
            [NSSet setWithObjects:@(HKMedicationDoseEventLogStatusNotInteracted),
                                  @(HKMedicationDoseEventLogStatusNotificationNotSent),
                                  @(HKMedicationDoseEventLogStatusSnoozed), @(HKMedicationDoseEventLogStatusNotLogged), nil]];
        NSString *what = tr("when doses were due").toNSString();
        __block bool isOver = false;
        const auto finish = ^(NSArray<HKSample *> *found, bool isKnown) {
            if (isOver)
                return;
            isOver = true;
            answers->records.plansKnown = isKnown;
            for (HKSample *sample in found) {
                HKMedicationDoseEvent *dose = static_cast<HKMedicationDoseEvent *>(sample);
                HKUserAnnotatedMedication *medication = medicationOf(dose, medications);
                if (medication && dose.scheduledDate)
                    answers->records.planned.push_back({moment(dose.scheduledDate, dose), nameOf(medication)});
            }
            answered(what, group, answers, nil);
        };
        HKSampleQuery *query = [[HKSampleQuery alloc] initWithSampleType:HKObjectType.medicationDoseEventType
                                                               predicate:unmarked
                                                                   limit:HKObjectQueryNoLimit
                                                         sortDescriptors:nil
                                                          resultsHandler:^(HKSampleQuery *, NSArray<HKSample *> *found,
                                                                           NSError *error) {
            const bool isKnown = !error || error.code == HKErrorNoData;
            dispatch_async(dispatch_get_main_queue(), ^{ finish(found, isKnown); });
        }];
        run(query, what, group, answers);
        HKHealthStore *store = m_store;
        after(ForPlans, ^{
            if (!isOver)
                [store stopQuery:query];
            finish(nil, false);
        });
    }
#endif

    void query(Kinds kinds, bool isAllowed = true)
    {
        const auto answers = std::make_shared<Answers>();
        answers->needsMedications = !isAllowed;
        NSCalendar *calendar = [NSCalendar calendarWithIdentifier:NSCalendarIdentifierGregorian];
        NSDate *today = [calendar startOfDayForDate:NSDate.date];
        answers->records.today = dayOf(today, calendar);
        dispatch_group_t group = dispatch_group_create();

        if (kinds.mood) {
            if (@available(iOS 18.0, *)) {
                samples(HKObjectType.stateOfMindType, nil, tr("mood"), group, answers, ^(HKSample *sample) {
                    HKStateOfMind *mood = static_cast<HKStateOfMind *>(sample);
                    id name = mood.metadata[HKMetadataKeySyncIdentifier];
                    answers->records.moods.push_back({moment(mood.startDate, mood), mood.valence,
                                                      mood.kind == HKStateOfMindKindDailyMood,
                                                      [name isKindOfClass:NSString.class] ? [name UTF8String] : ""});
                });
            }
        }
        if (kinds.sleep) {
            samples([HKObjectType categoryTypeForIdentifier:HKCategoryTypeIdentifierSleepAnalysis], nil, tr("sleep"), group,
                    answers, ^(HKSample *sample) {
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
            NSString *what = tr("steps").toNSString();
            query.initialResultsHandler = ^(HKStatisticsCollectionQuery *, HKStatisticsCollection *days, NSError *error) {
                dispatch_async(dispatch_get_main_queue(), ^{
                    for (HKStatistics *day in days.statistics) {
                        if (HKQuantity *sum = day.sumQuantity)
                            answers->records.steps.push_back({dayOf(day.startDate, calendar),
                                                              [sum doubleValueForUnit:HKUnit.countUnit]});
                    }
                    answered(what, group, answers, error);
                });
            };
            run(query, what, group, answers);
            stepHours(group, answers);
        }

#ifdef BASSET_HAS_MEDICATIONS
        if (kinds.medications) {
            if (@available(iOS 26.0, *))
                medications(group, answers);
        }
#endif

        QPointer<AppleHealth> self(this);
        const int run = m_run;
        watch(answers, run, 0);
        dispatch_group_notify(group, dispatch_get_main_queue(), ^{
            if (!self || self->m_run != run)
                return;
            // Part of the records could look like all of them, so it is all or nothing.
            if (answers->error)
                self->fail(QString::fromNSString(answers->error.localizedDescription));
            else if (answers->noMedications)
                self->fail(tr("Apple Health did not answer which medications the app may read. Try again with only "
                              "Medications switched on, or switch it off to bring in the rest."));
            else
                emit self->finished(answers->records, {});
        });
    }

    void samples(HKSampleType *type, NSPredicate *which, const QString &name, dispatch_group_t group,
                 const std::shared_ptr<Answers> &shared, void (^take)(HKSample *))
    {
        const std::shared_ptr<Answers> answers = shared; // the block needs a copy of its own
        NSString *what = name.toNSString();
        HKSampleQuery *query = [[HKSampleQuery alloc] initWithSampleType:type
                                                               predicate:which
                                                                   limit:HKObjectQueryNoLimit
                                                         sortDescriptors:nil
                                                          resultsHandler:^(HKSampleQuery *, NSArray<HKSample *> *found,
                                                                           NSError *error) {
            dispatch_async(dispatch_get_main_queue(), ^{
                for (HKSample *sample in found)
                    take(sample);
                answered(what, group, answers, error);
            });
        }];
        run(query, what, group, answers);
    }

    static void keepError(const std::shared_ptr<Answers> &answers, NSError *error)
    {
        // A kind without records is an answer, not a problem.
        if (error && error.code != HKErrorNoData)
            answers->error = error;
    }

    HKHealthStore *m_store = [[HKHealthStore alloc] init];
    int m_run = 0; // answers to an earlier look are too late
};
}

std::unique_ptr<HealthReader> HealthReader::create()
{
    if (!HKHealthStore.isHealthDataAvailable)
        return nullptr;
    return std::make_unique<AppleHealth>();
}
