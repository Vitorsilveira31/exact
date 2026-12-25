import ExactAppModules

import struct ExactModules.CallContext

final class AskerModule: ExactModule {
  func answer(context _: CallContext, args: LocalAsker_AnswerArgs) async throws -> String {
    args.name
  }
}
