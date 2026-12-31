// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Prints the words in a picture, so that an automatic build on a Mac can check a screen
// that Apple draws: swift tools/read_text.swift picture.png

import Foundation
import Vision

let request = VNRecognizeTextRequest()
try VNImageRequestHandler(url: URL(fileURLWithPath: CommandLine.arguments[1])).perform([request])
for line in request.results ?? [] {
    print(line.topCandidates(1).first?.string ?? "")
}
