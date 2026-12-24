#import <AuthenticationServices/AuthenticationServices.h>

NS_ASSUME_NONNULL_BEGIN
@interface FixtureSession : NSObject
@property(nonatomic, weak) id presentationContextProvider;
@property(nonatomic) BOOL prefersEphemeralWebBrowserSession;
- (instancetype)initWithURL:(NSURL *)url callbackURLScheme:(NSString *)scheme
          completionHandler:(ASWebAuthenticationSessionCompletionHandler)completionHandler;
- (BOOL)start;
- (void)cancel;
@end

@interface FixturePresenter : NSObject
@property(nonatomic, copy) void (^onStart)(void (^ NS_SWIFT_SENDABLE)(void));
@end

NS_ASSUME_NONNULL_END
