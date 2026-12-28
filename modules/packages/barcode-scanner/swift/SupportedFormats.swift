import ExactModules

extension ExactBarcodeScannerModule {
  func getSupportedFormats(
    context: CallContext, args: ExactBarcodeScanner_GetSupportedFormatsArgs
  ) async throws -> [BarcodeFormat] {
    let known = Array(ScannerFormats.names.keys)
    return BarcodeFormat.allCases.filter {
      !ScannerFormats.types(of: [$0], among: known).isEmpty
    }
  }
}
