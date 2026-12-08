// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// LIVEnPERF Companion, iOS: the only native code of the app. A thin pipe between the web code (js/midi/native.js) and
// CoreMIDI, with the contract of web/app/NATIVE.txt. It speaks UMP words (MIDI 1.0 protocol); the bytes <-> UMP work
// and the SysEx reassembly are in js/midi/ump.js, tested with the rest of the app. The FM-1 is USB class compliant:
// no driver, no permission prompt.
import Foundation
import UIKit
import CoreMIDI
import Capacitor

@objc(LnpMidiPlugin)
public class LnpMidiPlugin: CAPPlugin, CAPBridgedPlugin {
    public let identifier = "LnpMidiPlugin"
    public let jsName = "LnpMidi"
    public let pluginMethods: [CAPPluginMethod] = [
        CAPPluginMethod(name: "list", returnType: CAPPluginReturnPromise),
        CAPPluginMethod(name: "open", returnType: CAPPluginReturnPromise),
        CAPPluginMethod(name: "send", returnType: CAPPluginReturnPromise),
        CAPPluginMethod(name: "close", returnType: CAPPluginReturnPromise),
        CAPPluginMethod(name: "keepAwake", returnType: CAPPluginReturnPromise),
    ]

    private struct Opened { let inPort: MIDIPortRef; let src: MIDIEndpointRef; let dst: MIDIEndpointRef }
    private struct Entity { let id: String; let name: String; let src: MIDIEndpointRef; let dst: MIDIEndpointRef }
    private var client = MIDIClientRef()
    private var outPort = MIDIPortRef()
    private var ready = false
    private var opened: [String: Opened] = [:]          // (touched on the main queue only)
    private static let umpSize = [1, 1, 1, 2, 2, 4, 1, 1, 2, 2, 2, 3, 3, 4, 4, 4]

    override public func load() {
        let s = MIDIClientCreateWithBlock("LIVEnPERF" as CFString, &client) { [weak self] note in
            guard note.pointee.messageID == .msgSetupChanged else { return }
            DispatchQueue.main.async { self?.setupChanged() }
        }
        ready = s == noErr && MIDIOutputPortCreate(client, "LIVEnPERF out" as CFString, &outPort) == noErr
    }

    // ports: the entities with both a source and a destination, online now; the id is the entity's unique id, so the
    // same FM-1 unplugged and plugged again has the same id
    private func entities() -> [Entity] {
        var out: [Entity] = []
        for d in 0..<MIDIGetNumberOfDevices() {
            let dev = MIDIGetDevice(d)
            if intProp(dev, kMIDIPropertyOffline) != 0 { continue }
            for e in 0..<MIDIDeviceGetNumberOfEntities(dev) {
                let ent = MIDIDeviceGetEntity(dev, e)
                guard MIDIEntityGetNumberOfSources(ent) > 0, MIDIEntityGetNumberOfDestinations(ent) > 0 else { continue }
                let src = MIDIEntityGetSource(ent, 0), dst = MIDIEntityGetDestination(ent, 0)
                if intProp(ent, kMIDIPropertyOffline) != 0 || intProp(src, kMIDIPropertyOffline) != 0 { continue }
                let name = strProp(src, kMIDIPropertyDisplayName) ?? strProp(dev, kMIDIPropertyName) ?? "MIDI"
                out.append(Entity(id: String(intProp(ent, kMIDIPropertyUniqueID)), name: name, src: src, dst: dst))
            }
        }
        return out
    }
    private func intProp(_ o: MIDIObjectRef, _ k: CFString) -> Int32 {
        var v: Int32 = 0
        MIDIObjectGetIntegerProperty(o, k, &v)
        return v
    }
    private func strProp(_ o: MIDIObjectRef, _ k: CFString) -> String? {
        var s: Unmanaged<CFString>?
        guard MIDIObjectGetStringProperty(o, k, &s) == noErr, let v = s else { return nil }
        return v.takeRetainedValue() as String
    }

    @objc func list(_ call: CAPPluginCall) {
        DispatchQueue.main.async {
            guard self.ready else { return call.resolve(["ump": true, "ports": []]) }
            call.resolve(["ump": true, "ports": self.entities().map { ["id": $0.id, "name": $0.name] }])
        }
    }

    @objc func open(_ call: CAPPluginCall) {
        guard let id = call.getString("id") else { return call.reject("id missing") }
        DispatchQueue.main.async {
            self.drop(id)                                   // (opened again: the old connection goes first)
            guard self.ready, let e = self.entities().first(where: { $0.id == id }) else {
                return call.reject("port not there", "GONE")
            }
            var inPort = MIDIPortRef()
            let s = MIDIInputPortCreateWithProtocol(self.client, "LIVEnPERF in" as CFString, ._1_0, &inPort) { [weak self] list, _ in
                let words = LnpMidiPlugin.words(list)
                if words.isEmpty { return }
                DispatchQueue.main.async {                  // (in order, on the queue the bridge expects)
                    guard let self = self, self.opened[id] != nil else { return }
                    self.notifyListeners("message", data: ["id": id, "words": words])
                }
            }
            guard s == noErr else { return call.reject("input port: \(s)") }
            let c = MIDIPortConnectSource(inPort, e.src, nil)
            guard c == noErr else { MIDIPortDispose(inPort); return call.reject("connect: \(c)") }
            self.opened[id] = Opened(inPort: inPort, src: e.src, dst: e.dst)
            call.resolve()
        }
    }

    // words: UMP words of whole messages; sent as event lists of at most 128 words, in order
    @objc func send(_ call: CAPPluginCall) {
        guard let id = call.getString("id") else { return call.reject("id missing") }
        let w: [UInt32] = call.getArray("words", []).compactMap { v in
            if let n = v as? NSNumber { return n.uint32Value }
            if let n = v as? Int { return UInt32(truncatingIfNeeded: n) }
            if let n = v as? Double { return UInt32(truncatingIfNeeded: Int64(n)) }
            return nil
        }
        DispatchQueue.main.async {
            guard let o = self.opened[id] else { return call.reject("port not open", "GONE") }
            var i = 0
            while i < w.count {
                var j = i                                   // (whole UMPs, up to 128 words)
                while j < w.count {
                    let n = LnpMidiPlugin.umpSize[Int(w[j] >> 28)]
                    if j + n > w.count || (j + n - i > 128 && j > i) { break }
                    j += n
                }
                if j == i { break }                         // (a cut UMP at the end: not sent)
                let s = self.sendList(Array(w[i..<j]), to: o.dst)
                if s != noErr { return call.reject("send: \(s)", "GONE") }
                i = j
            }
            call.resolve()
        }
    }
    private func sendList(_ w: [UInt32], to dst: MIDIEndpointRef) -> OSStatus {
        let size = 1024 + w.count * 16
        let buf = UnsafeMutableRawPointer.allocate(byteCount: size, alignment: 8)
        defer { buf.deallocate() }
        let list = buf.bindMemory(to: MIDIEventList.self, capacity: 1)
        var pkt: UnsafeMutablePointer<MIDIEventPacket>? = MIDIEventListInit(list, ._1_0)
        var k = 0
        while k < w.count {
            let n = LnpMidiPlugin.umpSize[Int(w[k] >> 28)]
            guard let cur = pkt else { return -1 }
            pkt = w.withUnsafeBufferPointer { MIDIEventListAdd(list, size, cur, 0, n, $0.baseAddress! + k) }
            k += n
        }
        if pkt == nil { return -1 }
        return MIDISendEventList(outPort, dst, list)
    }

    @objc func close(_ call: CAPPluginCall) {
        let id = call.getString("id") ?? ""
        DispatchQueue.main.async { self.drop(id); call.resolve() }
    }

    // the stage view keeps the screen on (the web's Wake Lock is not dependable in the iOS web view)
    @objc func keepAwake(_ call: CAPPluginCall) {
        let on = call.getBool("on") ?? false
        DispatchQueue.main.async { UIApplication.shared.isIdleTimerDisabled = on; call.resolve() }
    }

    private func drop(_ id: String) {
        guard let o = opened.removeValue(forKey: id) else { return }
        MIDIPortDisconnectSource(o.inPort, o.src)
        MIDIPortDispose(o.inPort)
    }

    // a device came or went: an open port that is no longer there is lost (the app reconnects by itself)
    private func setupChanged() {
        let now = Set(entities().map { $0.id })
        for id in Array(opened.keys) where !now.contains(id) {
            drop(id)
            notifyListeners("state", data: ["id": id, "state": "disconnected"])
        }
        notifyListeners("state", data: ["id": "", "state": "changed"])
    }

    // the words of every packet of an event list (packets can be longer than the struct's 64 words: read in place)
    static func words(_ list: UnsafePointer<MIDIEventList>) -> [Int] {
        var out: [Int] = []
        let off = MemoryLayout<MIDIEventPacket>.offset(of: \MIDIEventPacket.words) ?? 12
        for p in list.unsafeSequence() {
            let n = Int(p.pointee.wordCount)
            let w = (UnsafeRawPointer(p) + off).assumingMemoryBound(to: UInt32.self)
            for k in 0..<n { out.append(Int(w[k])) }
        }
        return out
    }
}

// the web view with the plugin registered (App.swift's CapacitorView uses it)
public class LnpBridgeViewController: CAPBridgeViewController {
    override public func capacitorDidLoad() {
        bridge?.registerPluginInstance(LnpMidiPlugin())
    }
}
