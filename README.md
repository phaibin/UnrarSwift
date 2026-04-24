# UnrarSwift

`UnrarSwift` wraps the official `unrar` C++ sources as a Swift Package and exposes a small Swift API for listing and extracting `.rar` archives.

## Package layout

- `UnrarSwift`: Swift wrapper API.
- `CUnrarBridge`: C-compatible bridge over the upstream C++ library.

## Usage

```swift
import Foundation
import UnrarSwift

let archive = UnrarArchive(path: "/path/to/archive.rar")
let entries = try archive.listEntries()
try archive.extractAll(to: URL(fileURLWithPath: "/tmp/output", isDirectory: true))
try archive.extractEntry(
    at: "folder/file.txt",
    to: URL(fileURLWithPath: "/tmp/single-output", isDirectory: true)
)
```
