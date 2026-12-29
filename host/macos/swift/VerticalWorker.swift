import Foundation

func workerVertical(
  _: WorkerCoreTextMeasurer, _ runs: UnsafeBufferPointer<ExactSceneMeasureRun>,
  _ p: ExactSceneMeasureParagraph, _ bytes: UnsafeBufferPointer<UInt8>, _ offer: Float
) -> ExactSceneMetrics? {
  guard p.direction & 4 != 0 else { return nil }
  var result = ExactSceneMetrics()
  var paragraph = p
  measureStyledTextMac(
    runs.baseAddress, runs.count, &paragraph, bytes.baseAddress, bytes.count, offer, &result)
  return result
}
