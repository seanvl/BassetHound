// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Saving moods in Apple Health, on iPhone and iPad.

#include "healthwriter.h"

#include <QPointer>

#import <HealthKit/HealthKit.h>

namespace {
NSString *text(const std::string &from)
{
    return [NSString stringWithUTF8String:from.c_str()] ?: @"";
}

API_AVAILABLE(ios(18.0))
HKStateOfMind *sampleOf(const HealthWriter::Mood &mood)
{
    NSDate *when = [NSDate dateWithTimeIntervalSince1970:double(mood.when.utc) / 1000];
    // The name of the place's time zone if the device is still there, or else only its offset.
    NSTimeZone *zone = NSTimeZone.localTimeZone;
    if ([zone secondsFromGMTForDate:when] != mood.when.offset * 60)
        zone = [NSTimeZone timeZoneForSecondsFromGMT:mood.when.offset * 60] ?: zone;
    return [HKStateOfMind stateOfMindWithDate:when
                                         kind:mood.wholeDay ? HKStateOfMindKindDailyMood : HKStateOfMindKindMomentaryEmotion
                                      valence:mood.value
                                       labels:@[]
                                 associations:@[]
                                     metadata:@{HKMetadataKeySyncIdentifier : text(mood.id),
                                                HKMetadataKeySyncVersion : @(mood.version),
                                                HKMetadataKeyTimeZone : zone.name}];
}

class AppleHealthWriter : public HealthWriter
{
public:
    void ask() override
    {
        if (@available(iOS 18.0, *)) {
            QPointer<AppleHealthWriter> self(this);
            [m_store requestAuthorizationToShareTypes:[NSSet setWithObject:HKObjectType.stateOfMindType]
                                            readTypes:nil
                                           completion:^(BOOL, NSError *error) {
                dispatch_async(dispatch_get_main_queue(), ^{
                    if (self)
                        emit self->asked(self->mayShare(), QString::fromNSString(error.localizedDescription ?: @""));
                });
            }];
            return;
        }
        QMetaObject::invokeMethod(this, [this] {
            emit asked(false, tr("Saving moods in Apple Health needs iOS 18 or newer."));
        }, Qt::QueuedConnection);
    }

    void change(const std::vector<Mood> &moods, const std::vector<std::string> &gone) override
    {
        if (@available(iOS 18.0, *)) {
            if (!mayShare()) {
                answer(false, tr("it is not allowed in the Health app"));
                return;
            }
            NSMutableArray<HKStateOfMind *> *samples = [NSMutableArray array];
            NSMutableSet<NSString *> *wanted = [NSMutableSet set];
            NSMutableSet<NSString *> *unwanted = [NSMutableSet set];
            for (const Mood &mood : moods) {
                [samples addObject:sampleOf(mood)];
                [wanted addObject:text(mood.id)];
            }
            for (const std::string &id : gone)
                [unwanted addObject:text(id)];
            find([wanted setByAddingObjectsFromSet:unwanted], samples, unwanted);
            return;
        }
        answer(false, tr("it needs iOS 18 or newer"));
    }

private:
    bool mayShare() const
    {
        if (@available(iOS 18.0, *))
            return [m_store authorizationStatusForType:HKObjectType.stateOfMindType] == HKAuthorizationStatusSharingAuthorized;
        return false;
    }

    void answer(bool done, const QString &error)
    {
        QMetaObject::invokeMethod(this, [this, done, error] { emit finished(done, error); }, Qt::QueuedConnection);
    }

    // First what is there already, because the app may have been stopped before it could note
    // that something was saved or taken out.
    API_AVAILABLE(ios(18.0))
    void find(NSSet<NSString *> *ids, NSArray<HKStateOfMind *> *samples, NSSet<NSString *> *unwanted)
    {
        QPointer<AppleHealthWriter> self(this);
        HKSampleQuery *query = [[HKSampleQuery alloc]
            initWithSampleType:HKObjectType.stateOfMindType
                     predicate:[HKQuery predicateForObjectsWithMetadataKey:HKMetadataKeySyncIdentifier allowedValues:ids.allObjects]
                         limit:HKObjectQueryNoLimit
               sortDescriptors:nil
                resultsHandler:^(HKSampleQuery *, NSArray<HKSample *> *found, NSError *error) {
            dispatch_async(dispatch_get_main_queue(), ^{
                if (!self)
                    return;
                if (error && error.code != HKErrorNoData) {
                    self->answer(false, QString::fromNSString(error.localizedDescription));
                    return;
                }
                NSMutableDictionary<NSString *, NSNumber *> *versions = [NSMutableDictionary dictionary];
                NSMutableArray<HKObject *> *leaving = [NSMutableArray array];
                for (HKSample *sample in found) {
                    NSString *key = sample.metadata[HKMetadataKeySyncIdentifier];
                    if ([unwanted containsObject:key])
                        [leaving addObject:sample];
                    else
                        versions[key] = sample.metadata[HKMetadataKeySyncVersion];
                }
                NSMutableArray<HKObject *> *coming = [NSMutableArray array];
                for (HKStateOfMind *sample in samples) {
                    NSNumber *there = versions[sample.metadata[HKMetadataKeySyncIdentifier]];
                    if (!there || there.integerValue < [sample.metadata[HKMetadataKeySyncVersion] integerValue])
                        [coming addObject:sample];
                }
                self->takeOut(leaving, coming);
            });
        }];
        [m_store executeQuery:query];
    }

    void takeOut(NSArray<HKObject *> *leaving, NSArray<HKObject *> *coming)
    {
        if (leaving.count == 0) {
            save(coming);
            return;
        }
        QPointer<AppleHealthWriter> self(this);
        [m_store deleteObjects:leaving withCompletion:^(BOOL done, NSError *error) {
            dispatch_async(dispatch_get_main_queue(), ^{
                if (!self)
                    return;
                if (done)
                    self->save(coming);
                else
                    self->answer(false, QString::fromNSString(error.localizedDescription ?: @""));
            });
        }];
    }

    void save(NSArray<HKObject *> *coming)
    {
        if (coming.count == 0) {
            answer(true, {});
            return;
        }
        QPointer<AppleHealthWriter> self(this);
        [m_store saveObjects:coming withCompletion:^(BOOL done, NSError *error) {
            dispatch_async(dispatch_get_main_queue(), ^{
                if (self)
                    self->answer(done, QString::fromNSString(error.localizedDescription ?: @""));
            });
        }];
    }

    HKHealthStore *m_store = [[HKHealthStore alloc] init];
};
}

std::unique_ptr<HealthWriter> HealthWriter::create()
{
    if (!HKHealthStore.isHealthDataAvailable)
        return nullptr;
    return std::make_unique<AppleHealthWriter>();
}
