import ExactModules
import UIKit

extension ExactModuleContext {
  public func hingeView(_ call: CallContext) throws -> UIView? {
    try sdk(call).anchor
  }
}
