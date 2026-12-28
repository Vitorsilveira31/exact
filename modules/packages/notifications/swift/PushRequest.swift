import UserNotifications

func remoteRequest(_ request: UNNotificationRequest) -> Bool {
  request.trigger is UNPushNotificationTrigger
}
