// Shows a layer as Core Animation does on a screen, and reads its pixels.
import Metal
import QuartzCore

@MainActor final class Screen {
  let device = MTLCreateSystemDefaultDevice()!
  let texture: MTLTexture
  let queue: MTLCommandQueue
  let renderer: CARenderer
  let (width, height, scale): (Int, Int, Int)

  init(width: Int, height: Int, scale: Int) {
    (self.width, self.height, self.scale) = (width, height, scale)
    let size = MTLTextureDescriptor.texture2DDescriptor(
      pixelFormat: .bgra8Unorm, width: width * scale, height: height * scale, mipmapped: false)
    size.usage = [.renderTarget, .shaderRead]
    size.storageMode = .shared
    texture = device.makeTexture(descriptor: size)!
    queue = device.makeCommandQueue()!
    renderer = CARenderer(
      mtlTexture: texture, options: [kCARendererMetalCommandQueue: queue])
  }

  /// The pixels of a drawing on a white page, from the top left: blue, green, red and alpha.
  func pixels(_ drawing: CALayer) -> [UInt8] {
    let page = CALayer()
    CATransaction.begin()
    CATransaction.setDisableActions(true)
    page.bounds = CGRect(x: 0, y: 0, width: width, height: height)
    page.anchorPoint = .zero
    page.backgroundColor = CGColor(gray: 1, alpha: 1)
    page.transform = CATransform3DMakeScale(CGFloat(scale), CGFloat(scale), 1)
    let parent = drawing.superlayer
    page.addSublayer(drawing)
    renderer.layer = page
    renderer.bounds = CGRect(x: 0, y: 0, width: width * scale, height: height * scale)
    CATransaction.commit()
    CATransaction.flush()
    renderer.beginFrame(atTime: CACurrentMediaTime(), timeStamp: nil)
    renderer.addUpdate(renderer.bounds)
    renderer.render()
    renderer.endFrame()
    let done = queue.makeCommandBuffer()!
    done.commit()
    done.waitUntilCompleted()
    parent?.addSublayer(drawing)
    var bytes = [UInt8](repeating: 0, count: width * height * scale * scale * 4)
    texture.getBytes(
      &bytes, bytesPerRow: width * scale * 4,
      from: MTLRegionMake2D(0, 0, width * scale, height * scale), mipmapLevel: 0)
    return bytes
  }
}
