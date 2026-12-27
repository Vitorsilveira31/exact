#include "../desktop/native-http.h"

// One ephemeral task per active source. The main queue serializes data,
// cancellation and timers with screen updates.
@interface EXTransfer : NSObject <NSURLSessionDataDelegate> {
@public
    HttpReply reply;
}
@property(nonatomic, weak) EXScreen *screen;
@property(nonatomic, strong) NSURLSession *session;
- (void)start;
- (void)cancel;
@end

@implementation EXTransfer
- (void)cancel {
    self.screen = nil;
    [self.session invalidateAndCancel];
    self.session = nil;
}

- (void)finish:(BOOL)success {
    EXScreen *screen = self.screen;
    if (screen.transfers[@(reply.source)] != self) return;
    [screen.transfers removeObjectForKey:@(reply.source)];
    [self cancel];
    if (!success) reply.status = 0;
    [screen markTime];
    http_finish(&reply);
    [screen refresh];
}

- (void)start {
    int i = reply.source;
    NSURL *url = reply.route == HTTP_DENY ? nil :
        [NSURL URLWithString:string(ex_request_url(i)) encodingInvalidCharacters:NO];
    if (!url.host.length || url.user || url.password) {
        // Finish outside the refresh that discovered the request.
        [NSOperationQueue.mainQueue addOperationWithBlock:^{ [self finish:NO]; }];
        return;
    }
    NSURLSessionConfiguration *config = NSURLSessionConfiguration.ephemeralSessionConfiguration;
    config.HTTPCookieStorage = nil;
    config.URLCredentialStorage = nil;
    config.URLCache = nil;
    config.connectionProxyDictionary = @{};
    config.timeoutIntervalForRequest = http_timeout(reply.route);
    if (reply.route != HTTP_STREAM) config.timeoutIntervalForResource = config.timeoutIntervalForRequest;
    self.session = [NSURLSession sessionWithConfiguration:config delegate:self delegateQueue:NSOperationQueue.mainQueue];

    NSMutableURLRequest *request = [NSMutableURLRequest requestWithURL:url];
    request.HTTPMethod = string(ex_request_method(i));
    request.timeoutInterval = config.timeoutIntervalForRequest;
    NSString *accept = reply.route == HTTP_STREAM ? @"application/x-ndjson" : @"application/json";
    [request setValue:accept forHTTPHeaderField:@"Accept"];
    [request setValue:@"no-store" forHTTPHeaderField:@"Cache-Control"];
    for (int j=0;;++j) {
        const char *name=ex_request_header(i,j,0);
        if (!*name) break;
        [request setValue:string(ex_request_header(i,j,1)) forHTTPHeaderField:string(name)];
    }
    const char *body = ex_request_body(i);
    if (*body) {
        [request setValue:@"application/json" forHTTPHeaderField:@"Content-Type"];
        request.HTTPBody = [NSData dataWithBytes:body length:strlen(body)];
    }
    [[self.session dataTaskWithRequest:request] resume];
}

- (void)URLSession:(NSURLSession *)session task:(NSURLSessionTask *)task
    willPerformHTTPRedirection:(NSHTTPURLResponse *)response newRequest:(NSURLRequest *)request
    completionHandler:(void (^)(NSURLRequest *))completion {
    completion(nil);
}

- (void)URLSession:(NSURLSession *)session dataTask:(NSURLSessionDataTask *)task
    didReceiveResponse:(NSURLResponse *)response
    completionHandler:(void (^)(NSURLSessionResponseDisposition))completion {
    if (!self.screen || ![response isKindOfClass:NSHTTPURLResponse.class]) {
        completion(NSURLSessionResponseCancel);
        return;
    }
    reply.status = (int)((NSHTTPURLResponse *)response).statusCode;
    completion(NSURLSessionResponseAllow);
}

- (void)URLSession:(NSURLSession *)session dataTask:(NSURLSessionDataTask *)task
    didReceiveData:(NSData *)data {
    EXScreen *screen = self.screen;
    if (!screen || !data.length) return;
    if (!http_streaming(&reply)) {
        if (!http_append(&reply, data.bytes, data.length)) [self finish:YES];
        return;
    }
    const char *bytes = data.bytes;
    for (NSUInteger offset = 0; offset < data.length;) {
        int n = (int)MIN(data.length - offset, 65535);
        [screen markTime];
        if (!ex_chat_feed(reply.source, reply.token, bytes + offset, n, 0)) {
            [self finish:NO];
            return;
        }
        [screen refresh];
        if (!self.screen) return;
        offset += n;
    }
}

- (void)URLSession:(NSURLSession *)session task:(NSURLSessionTask *)task
    didCompleteWithError:(NSError *)error {
    [self finish:error == nil];
}
@end

static void syncRequests(EXScreen *screen) {
    int held = 0, control = 0;
    for (int i = 0; i < ex_request_count(); ++i) {
        EXTransfer *transfer = screen.transfers[@(i)];
        if (!transfer) continue;
        if (transfer->reply.token != ex_request_token(i)) {
            [transfer cancel];
            [screen.transfers removeObjectForKey:@(i)];
            continue;
        }
        held += transfer->reply.route == HTTP_HELD;
        control += transfer->reply.route == HTTP_CONTROL;
    }
    for (int i = 0; i < ex_request_count(); ++i) {
        int token = ex_request_token(i);
        if (token <= 0 || screen.transfers[@(i)]) continue;
        HttpRoute route = http_route(i, ex_request_url(i), ex_request_method(i), ex_request_body(i));
        if (route == HTTP_HELD && held++ >= 2) continue;
        if (route == HTTP_CONTROL && control++) continue;
        EXTransfer *transfer = [EXTransfer new];
        transfer->reply.source = i;
        transfer->reply.token = token;
        transfer->reply.route = route;
        transfer.screen = screen;
        screen.transfers[@(i)] = transfer;
        [transfer start];
    }
}
