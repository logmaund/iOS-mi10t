import Foundation
import CoreWLAN
let settings=try String(contentsOfFile:"pair/wifi.txt",encoding:.utf8).components(separatedBy:"\n")
guard settings.count>=2, settings[0].hasPrefix("BoltStage-"), settings[1].count==24,
    let iface=CWWiFiClient.shared().interface(withName:"en0"),iface.powerOn() else {exit(2)}
for _ in 0..<6 {
    let aps=try iface.scanForNetworks(withName:settings[0]).filter{ $0.ssid == settings[0] }
    if aps.count>1 {print("Multiple matches, stopping");exit(3)}
    if let ap=aps.first {
        do {
            try iface.associate(to:ap,password:settings[1])
            print("Joined the paired lab AP")
            exit(0)
        } catch {
            print("Could not join, CoreWLAN error",(error as NSError).code)
            exit(4)
        }
    }
    Thread.sleep(forTimeInterval:2)
}
print("Network unavailable")
exit(5)
