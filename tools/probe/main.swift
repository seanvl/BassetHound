import HealthKit
import UIKit

class App: UIResponder, UIApplicationDelegate {
    var window: UIWindow?
    let store = HKHealthStore()
    func application(_ application: UIApplication, didFinishLaunchingWithOptions options: [UIApplication.LaunchOptionsKey: Any]?) -> Bool {
        window = UIWindow(frame: UIScreen.main.bounds)
        window!.rootViewController = UIViewController()
        window!.rootViewController!.view.backgroundColor = .yellow
        window!.makeKeyAndVisible()
        DispatchQueue.main.asyncAfter(deadline: .now() + 2) {
            NSLog("PROBE asking")
            self.store.requestAuthorization(toShare: nil, read: [HKObjectType.stateOfMindType(), HKQuantityType(.stepCount)]) { ok, error in
                NSLog("PROBE answer \(ok) \(String(describing: error))")
            }
        }
        return true
    }
}
UIApplicationMain(CommandLine.argc, CommandLine.unsafeArgv, nil, NSStringFromClass(App.self))
