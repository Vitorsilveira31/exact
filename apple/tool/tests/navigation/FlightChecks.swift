import UIKit
import XCTest

// Hold the coordinator open while a revision changes the views it carries.
@MainActor final class UINavigationController {
  let lower = UIViewController()
  let upper = UIViewController()
  let containerView = UIView()
  let isAnimated = true
  var transitionCoordinator: UINavigationController? { self }
  var topViewController: UIViewController? { upper }
  var viewControllers: [UIViewController] { [lower, upper] }
  var end: ((Bool) -> Void)?
  func viewController(forKey key: UITransitionContextViewControllerKey) -> UIViewController? {
    key == .from ? lower : upper
  }
  func animate(alongsideTransition: (Bool) -> Void, completion: @escaping (Bool) -> Void) -> Bool {
    end = completion
    alongsideTransition(true)
    return true
  }
}
typealias UIViewControllerTransitionCoordinator = UINavigationController

struct ExactSceneNode { var node: UInt32 }
enum SceneTable: UInt32 { case node, routesource }
struct SceneRevision {
  var header = (whole: 0, revision: 1)
  var removals: [(key: UInt64, table: UInt32)] = []
  var route_sources: [(node: UInt32, source: UInt32)] = [(2, 1)]
}

@MainActor final class SessionView: UIView {
  var snapshot: SceneRevision? = SceneRevision()
  var entryByNode = [UInt32: UInt32]()
  var views = [UInt32: UIView]()
  let paint = CALayer()
  let shadow = CALayer()
  var installing = false
  func independentPaint(_ id: UInt32) -> CALayer? { id == 2 ? paint : nil }
  func keepsDepartingAttachment(_: CALayer) -> Bool { false }
}

@MainActor func outerShadowLayers(_ host: SessionView, _ id: UInt32) -> [CALayer] {
  id == 2 ? [host.shadow] : []
}

@MainActor func checkFlights() {
  let nav = UINavigationController()
  let host = SessionView()
  let parent = nav.upper.view!
  let source = UILabel(frame: CGRect(x: 0, y: 0, width: 80, height: 80))
  let photo = UIView(frame: CGRect(x: 20, y: 20, width: 240, height: 160))
  host.views = [1: source, 2: photo]
  photo.tag = 2
  nav.lower.view.addSubview(source)
  parent.layer.addSublayer(host.shadow)
  parent.layer.addSublayer(host.paint)
  parent.addSubview(photo)
  host.paint.frame = photo.frame
  host.paint.cornerRadius = 12
  photo.layer.cornerRadius = 12
  let layers = parent.layer.sublayers
  _ = raisedNodes(host, SceneRevision(), [])
  flySharedElements(host, nav)
  XCTAssertFalse(photo.superview === parent)
  XCTAssertEqual(host.paint.cornerRadius, photo.layer.cornerRadius, "paint corners")
  XCTAssertTrue(host.shadow.isHidden || host.shadow.superlayer !== parent.layer, "stray shadow")
  nav.end?(true)
  XCTAssertEqual(parent.layer.sublayers, layers, "the preceding layer covered the photo")
  XCTAssertFalse(host.shadow.isHidden)
  XCTAssertEqual(host.paint.cornerRadius, 12)

  flySharedElements(host, nav)
  syncSharedElements(host, applying: true)
  XCTAssertNil(source.layer.mask, "a recycled label inherits the old mask")
  XCTAssertFalse(source.isHidden)
  XCTAssertTrue(host.paint.superlayer === parent.layer, "the revision cannot restyle the paint")
  photo.layer.cornerRadius = 30
  photo.clipsToBounds = true
  parent.addSubview(photo)
  host.views[1] = UILabel()
  syncSharedElements(host, applying: false)
  nav.end?(true)
  XCTAssertEqual(photo.layer.cornerRadius, 30)
  XCTAssertTrue(photo.clipsToBounds)
  XCTAssertTrue(photo.superview === parent)

  host.views[1] = source
  let second = UIView(frame: photo.frame)
  let other = UIView(frame: source.frame)
  parent.addSubview(second)
  nav.lower.view.addSubview(other)
  host.views[3] = other
  host.views[4] = second
  _ = raisedNodes(host, SceneRevision(route_sources: [(4, 3)]), [])
  let both = parent.layer.sublayers
  flySharedElements(host, nav)
  XCTAssertFalse(second.superview === parent)
  syncSharedElements(host, applying: true)
  photo.layer.cornerRadius = 18
  syncSharedElements(host, applying: false)
  XCTAssertFalse(photo.superview === parent)
  nav.end?(true)
  XCTAssertEqual(photo.layer.cornerRadius, 18)
  XCTAssertEqual(parent.layer.sublayers, both)
  second.removeFromSuperview()

  let mask = CAShapeLayer()
  mask.frame = photo.bounds
  let cut = CAShapeLayer()
  cut.frame = photo.bounds
  host.paint.mask = mask
  photo.layer.mask = cut
  let resting = cut.frame
  flySharedElements(host, nav)
  XCTAssertEqual(host.paint.frame.height, cut.frame.height, accuracy: 0.1)
  XCTAssertEqual(photo.frame.height, cut.frame.height, accuracy: 0.1)
  syncSharedElements(host, applying: true)
  photo.removeFromSuperview()
  host.views[2] = nil
  syncSharedElements(host, applying: false)
  XCTAssertFalse(source.isHidden)
  XCTAssertNil(photo.superview)
  XCTAssertEqual(cut.frame, resting)
  nav.end?(true)

  host.views[2] = photo
  parent.addSubview(photo)
  source.transform = CGAffineTransform(rotationAngle: .pi / 4)
  flySharedElements(host, nav)
  XCTAssertTrue(photo.superview === parent, "a rotated photo flew as its bounding box")
  nav.end?(true)
  source.transform = .identity
  flySharedElements(host, nav)
  closeSharedElements(host)
  XCTAssertTrue(nav.containerView.subviews.isEmpty, "session closed before UIKit completed")
  XCTAssertTrue(photo.superview === parent)
  XCTAssertNil(source.layer.mask)
  nav.end?(true)
}
