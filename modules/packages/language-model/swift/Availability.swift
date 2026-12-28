import ExactModules
import FoundationModels

extension ExactLanguageModelModule {
  func availability(context _: CallContext, args _: ExactLanguageModel_AvailabilityArgs)
    async throws -> LanguageModelAvailability
  {
    func unavailable(_ reason: ModelReason) -> LanguageModelAvailability {
      .init(availability: .unavailable, reason: reason, leavesDevice: false)
    }
    guard #available(iOS 26, macOS 26, *) else { return unavailable(.os) }
    switch SystemLanguageModel.default.availability {
    case .available:
      return .init(availability: .available, reason: nil, leavesDevice: false)
    case .unavailable(let reason):
      switch reason {
      case .deviceNotEligible: return unavailable(.deviceNotEligible)
      case .appleIntelligenceNotEnabled: return unavailable(.notEnabled)
      case .modelNotReady: return unavailable(.modelNotReady)
      @unknown default: return unavailable(.notSupported)
      }
    }
  }
}
