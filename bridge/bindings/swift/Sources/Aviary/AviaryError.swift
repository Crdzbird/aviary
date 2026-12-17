import AviaryC
import Foundation

/// A failure the engine reported, or input this package refused before the engine saw it.
public struct AviaryError: Error, CustomStringConvertible {
    /// What kind of failure this is.
    public enum Kind: Int32, Sendable {
        case failed = 1, genesisSealed, badInput, notFound, outOfMemory
    }

    public let message: String
    public let kind: Kind
    public var description: String { "AviaryError: \(message)" }

    init(message: String, kind: Kind = .badInput) {
        self.message = message
        self.kind = kind
    }

    /// Why the engine call just made on this thread failed.
    static func last(_ what: String) -> AviaryError {
        let kind = Kind(rawValue: Int32(aviary_last_status().rawValue)) ?? .failed
        let reason = String(cString: aviary_last_error())
        return AviaryError(message: reason.isEmpty ? "\(what) failed" : "\(what): \(reason)", kind: kind)
    }
}
