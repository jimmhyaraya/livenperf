import SwiftUI
import Capacitor

// LIVEnPERF: the bridge with the MIDI module registered (LnpMidiPlugin.swift)
public struct CapacitorView: UIViewControllerRepresentable {
    public func makeUIViewController(context: Context) -> CAPBridgeViewController {
        LnpBridgeViewController()
    }

    public func updateUIViewController(_ vc: CAPBridgeViewController, context: Context) {}
}
