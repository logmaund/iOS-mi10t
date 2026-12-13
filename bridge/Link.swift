import Foundation
import CoreBluetooth
import CryptoKit

let service = CBUUID(string:"801e7115-12de-4278-99fa-a1a67d5253e0")
let statusID = CBUUID(string:"801e7115-12de-4278-99fa-a1a67d5253e1")
let buttonID = CBUUID(string:"801e7115-12de-4278-99fa-a1a67d5253e2")
let actions: [String:UInt8] = ["up":1, "down":2, "enter":3]
let parameters = Array(CommandLine.arguments.dropFirst())
let verb = parameters.first ?? "status"
let duration = verb == "watch" ? (Int(parameters.dropFirst().first ?? "90") ?? 90) : 15
func finish(_ message:String, _ code:Int32) -> Never {
    if !message.isEmpty {print(message)}
    fflush(stdout);exit(code)
}
func packet(_ d:Data, _ key:UInt8, _ secret:Data)->Data {
    let mac=HMAC<SHA256>.authenticationCode(for:d+Data([key]),using:SymmetricKey(data:secret))
    return Data([key])+Data(mac.prefix(16))
}
if verb=="selftest" {
    var d=Data(count:20)
    d[8]=2
    for key in ["up","down","enter"] {
        FileHandle.standardOutput.write(packet(d,actions[key]!,Data(count:32)))
    }
    exit(0)
}
if !["status","watch","radio"].contains(verb) && actions[verb]==nil {
    finish("Use radio, status, watch [seconds], up, down or enter",2)
}
func word(_ d:Data, _ i:Int)->UInt32 {
    d[i..<i+4].enumerated().reduce(0){$0 | (UInt32($1.element) << (8*$1.offset))}
}
func describe(_ d:Data) -> String {
    let flags=word(d,4)
    let sectors=(flags & 0x3f80ffff).nonzeroBitCount
    let card=Int(flags>>30)
    let hint = sectors == 19 && flags & 65536 != 0 ? ["waiting","PASS05","STOP05","ambiguous"][card] : "incomplete"
    let modes=["disk","menu idle","menu armed","key busy"]
    let mode=Int(d[8])<modes.count ? modes[Int(d[8])] : "unknown"
    let reasons=["ready","waiting for USB","suspended","HID unavailable","settling","window expired","EFI read","USB link lost","cancelled"]
    let index=Int(d[10]&0x3f)
    var detail=""
    if d[8] != 0 && d[10]&0x80 != 0 && index<reasons.count {
        detail=" | "+reasons[index]+(d[10]&0x40 != 0 ? " | startup USB event" : "")
    }
    return "ESP boot \(word(d,0)) | \(mode) | USB configured \(flags & 65536 != 0) | EFI \(sectors)/19 | result hint \(hint) | key acknowledgement \(d[9])"+detail
}

final class Link: NSObject, CBCentralManagerDelegate, CBPeripheralDelegate {
    var central:CBCentralManager!
    var device:CBPeripheral?
    var status:CBCharacteristic?
    var control:CBCharacteristic?
    var last=""
    var sent:UInt8?
    var connected=false
    var hadReading=false
    func start(){
        central=CBCentralManager(delegate:self,queue:.main)
        DispatchQueue.main.asyncAfter(deadline:.now()+Double(max(2,min(duration,3600)))){
            if verb=="watch" && self.hadReading {finish("Watch complete",0)}
            finish("No confirmed reply before timeout",1)
        }
    }
    func centralManagerDidUpdateState(_ c:CBCentralManager){
        switch c.state {
        case .poweredOn:
            if verb=="radio"{finish("Bluetooth available",0)}
            c.scanForPeripherals(withServices:[service])
        case .unauthorized:finish("Bluetooth permission required for RazerLink",3)
        case .poweredOff:finish("Bluetooth is off",3)
        case .unsupported:finish("Bluetooth unavailable",3)
        default:break
        }
    }
    func centralManager(_ c:CBCentralManager,didDiscover p:CBPeripheral,advertisementData:[String:Any],rssi:NSNumber){
        guard device==nil else{return}
        c.stopScan();device=p;p.delegate=self;c.connect(p)
    }
    func centralManager(_ c:CBCentralManager,didFailToConnect p:CBPeripheral,error:Error?){finish("ESP link failed",1)}
    func centralManager(_ c:CBCentralManager,didDisconnectPeripheral p:CBPeripheral,error:Error?){
        if verb != "watch"{finish("Disconnected",1)}
        connected=false;device=nil;status=nil;control=nil;last=""
        print("Disconnected, waiting for the Razer bridge");fflush(stdout)
        c.scanForPeripherals(withServices:[service])
    }
    func centralManager(_ c:CBCentralManager,didConnect p:CBPeripheral){
        connected=true;p.discoverServices([service])
    }
    func peripheral(_ p:CBPeripheral,didDiscoverServices error:Error?){
        guard let s=p.services?.first(where:{$0.uuid==service}) else {finish("Missing ESP service",1)}
        p.discoverCharacteristics([statusID,buttonID],for:s)
    }
    func peripheral(_ p:CBPeripheral,didDiscoverCharacteristicsFor s:CBService,error:Error?){
        status=s.characteristics?.first(where:{$0.uuid==statusID})
        control=s.characteristics?.first(where:{$0.uuid==buttonID})
        guard let st=status else {finish("No result characteristic",1)}
        p.readValue(for:st)
    }
    func readLater(_ p:CBPeripheral){
        DispatchQueue.main.asyncAfter(deadline:.now()+0.55){
            if self.connected,self.device===p,let st=self.status {p.readValue(for:st)}
        }
    }
    func peripheral(_ p:CBPeripheral,didUpdateValueFor ch:CBCharacteristic,error:Error?){
        guard error==nil, ch.uuid==statusID,let d=ch.value,d.count==20 else {finish("Bad status read",1)}
        hadReading=true
        let line=describe(d)
        if line != last {print(line);fflush(stdout);last=line}
        if verb=="watch"{readLater(p);return}
        guard let key=actions[verb] else {finish("",0)}
        if let old=sent {
            if d[9]==(old &+ 1) {finish("One navigation key sent and released",0)}
            if d[8]==3 {readLater(p);return}
            finish("No confirmed key. Check the screen before retrying.",1)
        }
        guard d[8]==2, let ctrl=control else {finish("Menu input is not physically armed",1)}
        let path=URL(fileURLWithPath:CommandLine.arguments[0]).standardizedFileURL.deletingLastPathComponent().appendingPathComponent("menu.key")
        guard let secret=try? Data(contentsOf:path),secret.count==32 else {finish("Missing board-specific pairing file",1)}
        sent=d[9]
        p.writeValue(packet(d,key,secret),for:ctrl,type:.withResponse)
    }
    func peripheral(_ p:CBPeripheral,didWriteValueFor ch:CBCharacteristic,error:Error?){
        if error != nil {finish("Menu request failed",1)}
        readLater(p)
    }
}
let client=Link()
client.start()
RunLoop.main.run()
