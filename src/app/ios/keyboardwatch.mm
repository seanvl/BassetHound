// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Where the keyboard is, on iPhone and iPad. Qt knows this too, but counts from a page that it
// may have moved itself, so the app asks the system.

#include "keyboard.h"

#include <QPointer>
#include <QWindow>

#import <UIKit/UIKit.h>

#include <array>

void watchKeyboard(QWindow *window, QObject *owner, std::function<void(QRectF, QSizeF)> tell)
{
    const auto look = [window = QPointer<QWindow>(window), owner = QPointer<QObject>(owner), tell](NSNotification *news) {
        if (!window || !owner)
            return;
        UIView *view = (__bridge UIView *)reinterpret_cast<void *>(window->winId());
        UIWindow *place = view.window;
        NSValue *frame = news.userInfo[UIKeyboardFrameEndUserInfoKey];
        if (!place || !place.screen || !frame || [news.name isEqualToString:UIKeyboardWillHideNotification]) {
            tell({}, {});
            return;
        }
        // The system counts from the corner of the screen. The window can be smaller than that.
        const CGRect keyboard = [place convertRect:frame.CGRectValue fromCoordinateSpace:place.screen.coordinateSpace];
        tell(QRectF::fromCGRect(keyboard), QSizeF::fromCGSize(place.bounds.size));
    };
    const std::array<NSNotificationName, 3> names = {UIKeyboardWillChangeFrameNotification, UIKeyboardDidChangeFrameNotification,
                                                     UIKeyboardWillHideNotification};
    for (NSNotificationName name : names) {
        id<NSObject> watcher = [NSNotificationCenter.defaultCenter addObserverForName:name object:nil
            queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification *news) { look(news); }];
        QObject::connect(owner, &QObject::destroyed, [watcher] { [NSNotificationCenter.defaultCenter removeObserver:watcher]; });
    }
}
