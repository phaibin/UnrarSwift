import Foundation
import Testing
@testable import UnrarSwift

@Test
func missingArchiveReturnsReadableError() throws {
    let archive = UnrarArchive(path: "/tmp/does-not-exist.rar")

    do {
        _ = try archive.listEntries()
        Issue.record("Expected missing archive to throw.")
    } catch let error as UnrarError {
        #expect(error == .operationFailed(code: 15, message: "Failed to open archive."))
    }
}
