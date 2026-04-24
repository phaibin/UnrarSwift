import CUnrarBridge
import Foundation

private let unrarSuccess: Int32 = 0
private let unrarDirectoryFlag = UInt32(UNRAR_ENTRY_FLAG_DIRECTORY)
private let unrarEncryptedFlag = UInt32(UNRAR_ENTRY_FLAG_ENCRYPTED)

public struct UnrarEntry: Sendable, Hashable {
    public let path: String
    public let compressedSize: UInt64
    public let uncompressedSize: UInt64
    public let isDirectory: Bool
    public let isEncrypted: Bool
}

public enum UnrarError: LocalizedError, Equatable {
    case operationFailed(code: Int32, message: String)

    public var errorDescription: String? {
        switch self {
        case let .operationFailed(code, message):
            return "Unrar failed with code \(code): \(message)"
        }
    }
}

public final class UnrarArchive: Sendable {
    public let archiveURL: URL
    public let password: String?

    public init(url: URL, password: String? = nil) {
        self.archiveURL = url
        self.password = password
    }

    public convenience init(path: String, password: String? = nil) {
        self.init(url: URL(fileURLWithPath: path), password: password)
    }

    public func listEntries() throws -> [UnrarEntry] {
        let collector = EntryCollector()
        let (code, message) = withErrorBuffer { errorBuffer in
            errorBuffer.withUnsafeMutableBufferPointer { buffer in
                archiveURL.path.withCString { archivePath in
                    withOptionalCString(password) { passwordCString in
                        let context = Unmanaged.passUnretained(collector).toOpaque()
                        let code = unrar_list_entries(
                            archivePath,
                            passwordCString,
                            unrarListCallback,
                            context,
                            buffer.baseAddress,
                            buffer.count
                        )
                        return (code, String(cString: buffer.baseAddress!))
                    }
                }
            }
        }

        guard code == unrarSuccess else {
            throw makeError(code: code, message: message)
        }

        return collector.entries
    }

    public func extractAll(to destinationURL: URL) throws {
        try FileManager.default.createDirectory(
            at: destinationURL,
            withIntermediateDirectories: true
        )

        let (code, message) = withErrorBuffer { errorBuffer in
            errorBuffer.withUnsafeMutableBufferPointer { buffer in
                archiveURL.path.withCString { archivePath in
                    destinationURL.path.withCString { destinationPath in
                        withOptionalCString(password) { passwordCString in
                            let code = unrar_extract_all(
                                archivePath,
                                destinationPath,
                                passwordCString,
                                buffer.baseAddress,
                                buffer.count
                            )
                            return (code, String(cString: buffer.baseAddress!))
                        }
                    }
                }
            }
        }

        guard code == unrarSuccess else {
            throw makeError(code: code, message: message)
        }
    }

    public func extractEntry(at entryPath: String, to destinationURL: URL) throws {
        try FileManager.default.createDirectory(
            at: destinationURL,
            withIntermediateDirectories: true
        )

        let (code, message) = withErrorBuffer { errorBuffer in
            errorBuffer.withUnsafeMutableBufferPointer { buffer in
                archiveURL.path.withCString { archivePath in
                    entryPath.withCString { entryPathCString in
                        destinationURL.path.withCString { destinationPath in
                            withOptionalCString(password) { passwordCString in
                                let code = unrar_extract_entry(
                                    archivePath,
                                    entryPathCString,
                                    destinationPath,
                                    passwordCString,
                                    buffer.baseAddress,
                                    buffer.count
                                )
                                return (code, String(cString: buffer.baseAddress!))
                            }
                        }
                    }
                }
            }
        }

        guard code == unrarSuccess else {
            throw makeError(code: code, message: message)
        }
    }

    private func makeError(code: Int32, message: String) -> UnrarError {
        let fallback = String(cString: unrar_error_description(code))
        let resolvedMessage = message.isEmpty ? fallback : message
        return .operationFailed(code: code, message: resolvedMessage)
    }
}

private final class EntryCollector {
    var entries: [UnrarEntry] = []
}

private func withErrorBuffer<T>(_ body: (inout [CChar]) -> T) -> T {
    var errorBuffer = Array<CChar>(repeating: 0, count: 512)
    return body(&errorBuffer)
}

private func withOptionalCString<R>(_ string: String?, _ body: (UnsafePointer<CChar>?) -> R) -> R {
    guard let string, !string.isEmpty else {
        return body(nil)
    }
    return string.withCString(body)
}

@_cdecl("unrarListCallback")
private func unrarListCallback(_ rawEntry: UnsafePointer<unrar_entry_info_t>?, _ context: UnsafeMutableRawPointer?) {
    guard
        let rawEntry,
        let context
    else {
        return
    }

    let entry = rawEntry.pointee
    let collector = Unmanaged<EntryCollector>.fromOpaque(context).takeUnretainedValue()
    collector.entries.append(
        UnrarEntry(
            path: String(cString: entry.path),
            compressedSize: entry.compressed_size,
            uncompressedSize: entry.uncompressed_size,
            isDirectory: (entry.flags & unrarDirectoryFlag) != 0,
            isEncrypted: (entry.flags & unrarEncryptedFlag) != 0
        )
    )
}
