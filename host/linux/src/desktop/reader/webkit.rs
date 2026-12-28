//! The part of WebKitGTK 6 that an `iframe` uses. The library opens when a window shows its
//! first `iframe`, so a presenter also starts on a system without it (LLP 1231.000 D20).
use futures_channel::oneshot;
#[cfg(feature = "guest-trial")]
use gtk4::{gio, glib::Error};
use gtk4::{
    gio::ffi as gio_ffi,
    glib::{
        ffi::{gboolean, gpointer, GBytes, GError, GType, GFALSE},
        gobject_ffi::{g_value_get_boxed, g_value_get_enum, GObject},
        translate::*,
        Bytes, Object, Value,
    },
    prelude::*,
    Widget,
};
use std::{ffi::c_char, future::Future, ptr};

type Text = *const c_char;
type Obj = *mut GObject;
type Ready = gio_ffi::GAsyncReadyCallback;
type Outcome = *mut gio_ffi::GAsyncResult;
type Cancel = *mut gio_ffi::GCancellable;

macro_rules! library {
    ($($(#[$only:meta])* $name:ident($($arg:ty),*) $(-> $ret:ty)?;)*) => {
        pub struct WebKit {
            $($(#[$only])* $name: unsafe extern "C" fn($($arg),*) $(-> $ret)?,)*
        }

        impl WebKit {
            pub fn open(name: &'static str) -> Result<Self, String> {
                let load = || unsafe {
                    let library = libloading::Library::new(name)?;
                    let webkit = Self {
                        $($(#[$only])* $name: *library.get(concat!(stringify!($name), "\0").as_bytes())?,)*
                    };
                    // GObject keeps the types that the library registers.
                    std::mem::forget(library);
                    Ok(webkit)
                };
                load().map_err(|error: libloading::Error| error.to_string())
            }
        }
    };
}

library! {
    webkit_web_context_get_default() -> Obj;
    webkit_web_view_get_type() -> GType;
    webkit_web_view_load_uri(Obj, Text);
    webkit_web_view_load_html(Obj, Text, Text);
    webkit_web_view_get_uri(Obj) -> Text;
    webkit_web_view_get_title(Obj) -> Text;
    webkit_web_view_stop_loading(Obj);
    webkit_web_view_can_go_back(Obj) -> gboolean;
    webkit_web_view_can_go_forward(Obj) -> gboolean;
    webkit_web_view_get_back_forward_list(Obj) -> Obj;
    webkit_web_view_go_to_back_forward_list_item(Obj, Obj);
    webkit_back_forward_list_get_nth_item(Obj, i32) -> Obj;
    webkit_back_forward_list_item_get_uri(Obj) -> Text;
    webkit_web_view_reload(Obj);
    webkit_web_view_reload_bypass_cache(Obj);
    webkit_web_view_evaluate_javascript(Obj, Text, isize, Text, Text, Cancel, Ready, gpointer);
    webkit_web_view_evaluate_javascript_finish(Obj, Outcome, *mut *mut GError) -> Obj;
    webkit_settings_new() -> Obj;
    webkit_network_session_new(Text, Text) -> Obj;
    webkit_network_session_new_ephemeral() -> Obj;
    webkit_network_session_get_cookie_manager(Obj) -> Obj;
    webkit_cookie_manager_set_persistent_storage(Obj, Text, i32);
    webkit_download_cancel(Obj);
    webkit_user_content_filter_store_new(Text) -> Obj;
    webkit_user_content_filter_store_save(Obj, Text, *mut GBytes, Cancel, Ready, gpointer);
    webkit_user_content_filter_store_save_finish(Obj, Outcome, *mut *mut GError) -> gpointer;
    webkit_user_content_filter_unref(gpointer);
    webkit_user_content_manager_new() -> Obj;
    webkit_user_content_manager_add_filter(Obj, gpointer);
    webkit_user_content_manager_remove_all_filters(Obj);
    webkit_user_content_manager_add_script(Obj, gpointer);
    webkit_user_content_manager_register_script_message_handler(Obj, Text, Text) -> gboolean;
    webkit_user_content_manager_register_script_message_handler_with_reply(Obj, Text, Text) -> gboolean;
    webkit_user_script_new_for_world(Text, i32, i32, Text, *const Text, *const Text) -> gpointer;
    webkit_user_script_unref(gpointer);
    webkit_script_message_reply_ref(gpointer) -> gpointer;
    webkit_script_message_reply_unref(gpointer);
    webkit_script_message_reply_return_value(gpointer, Obj);
    webkit_policy_decision_use(Obj);
    webkit_policy_decision_ignore(Obj);
    webkit_navigation_policy_decision_get_navigation_action(Obj) -> gpointer;
    webkit_navigation_action_get_navigation_type(gpointer) -> i32;
    webkit_navigation_action_is_user_gesture(gpointer) -> gboolean;
    webkit_navigation_action_is_redirect(gpointer) -> gboolean;
    webkit_navigation_action_get_request(gpointer) -> Obj;
    webkit_response_policy_decision_get_request(Obj) -> Obj;
    webkit_response_policy_decision_get_response(Obj) -> Obj;
    webkit_uri_response_get_status_code(Obj) -> u32;
    webkit_response_policy_decision_is_main_frame_main_resource(Obj) -> gboolean;
    webkit_response_policy_decision_is_mime_type_supported(Obj) -> gboolean;
    webkit_uri_request_get_uri(Obj) -> Text;
    webkit_uri_request_get_http_method(Obj) -> Text;
    #[cfg(feature = "guest-trial")]
    webkit_web_context_new() -> Obj;
    #[cfg(feature = "guest-trial")]
    webkit_web_context_get_security_manager(Obj) -> Obj;
    #[cfg(feature = "guest-trial")]
    webkit_web_context_register_uri_scheme(Obj, Text, unsafe extern "C" fn(Obj, gpointer), gpointer, unsafe extern "C" fn(gpointer));
    #[cfg(feature = "guest-trial")]
    webkit_security_manager_register_uri_scheme_as_secure(Obj, Text);
    #[cfg(feature = "guest-trial")]
    webkit_security_manager_register_uri_scheme_as_cors_enabled(Obj, Text);
    #[cfg(feature = "guest-trial")]
    webkit_uri_scheme_request_get_uri(Obj) -> Text;
    #[cfg(feature = "guest-trial")]
    webkit_uri_scheme_request_get_http_method(Obj) -> Text;
    #[cfg(feature = "guest-trial")]
    webkit_uri_scheme_request_finish_error(Obj, *mut GError);
    #[cfg(feature = "guest-trial")]
    webkit_uri_scheme_request_finish_with_response(Obj, Obj);
    #[cfg(feature = "guest-trial")]
    webkit_uri_scheme_response_new(*mut gio_ffi::GInputStream, i64) -> Obj;
    #[cfg(feature = "guest-trial")]
    webkit_uri_scheme_response_set_content_type(Obj, Text);
    #[cfg(feature = "guest-trial")]
    webkit_uri_scheme_response_set_http_headers(Obj, gpointer);
    #[cfg(feature = "guest-trial")]
    webkit_uri_scheme_response_set_status(Obj, u32, Text);
    #[cfg(feature = "guest-trial")]
    soup_message_headers_new(i32) -> gpointer;
    #[cfg(feature = "guest-trial")]
    soup_message_headers_append(gpointer, Text, Text);
    jsc_value_get_context(Obj) -> Obj;
    jsc_value_new_string_from_bytes(Obj, *mut GBytes) -> Obj;
    jsc_value_is_number(Obj) -> gboolean;
    jsc_value_to_double(Obj) -> f64;
    jsc_value_is_string(Obj) -> gboolean;
    jsc_value_to_string_as_bytes(Obj) -> *mut GBytes;
}

/// `WebKitPolicyDecisionType`
pub const NAVIGATION: i32 = 0;
pub const NEW_WINDOW: i32 = 1;
pub const RESPONSE: i32 = 2;

/// `WebKitLoadEvent`
pub const STARTED: i32 = 0;
pub const COMMITTED: i32 = 2;
pub const FINISHED: i32 = 3;

/// The address that a decision is about, and how the page came to ask.
pub struct Step {
    pub address: String,
    pub gesture: bool,
    pub link: bool,
    /// It goes through the history.
    pub history: bool,
    pub redirect: bool,
    pub get: bool,
}

/// What a server has answered with, and whether it is the page itself.
pub struct Response {
    pub address: Option<String>,
    pub main: bool,
    pub supported: bool,
    /// The HTTP status, or 0 without one.
    pub status: u32,
}

pub fn number(value: &Value) -> i32 {
    unsafe { g_value_get_enum(value.to_glib_none().0) }
}

fn raw(object: &impl IsA<Object>) -> Obj {
    object.as_ref().as_ptr()
}

impl WebKit {
    /// Hold the context of WebKit for good. Once a web page has come and gone, WebKit aborts when
    /// it frees the context at the end of the process.
    pub fn keep_context(&self) {
        let context: Object = unsafe { from_glib_none((self.webkit_web_context_get_default)()) };
        std::mem::forget(context);
    }

    pub fn view(&self, properties: &[(&str, Value)]) -> Option<Widget> {
        let class = unsafe { from_glib((self.webkit_web_view_get_type)()) };
        let builder = Object::builder_with_type(class);
        let each = properties.iter();
        let builder = each.fold(builder, |b, (name, value)| b.property(name, value));
        let view: Widget = builder.build().downcast().ok()?;
        // WebKit translates keys through a hidden text field, which would take the focus that
        // leaves the page.
        std::iter::successors(view.first_child(), Widget::next_sibling)
            .for_each(|hidden| hidden.set_can_focus(false));
        Some(view)
    }

    pub fn settings(&self) -> Object {
        unsafe { from_glib_full((self.webkit_settings_new)()) }
    }

    /// A network session that keeps what it learns in a folder, or only in memory.
    pub fn network(&self, folder: Option<&str>) -> Object {
        const SQLITE: i32 = 1;
        let session: Object = unsafe {
            from_glib_full(match folder {
                Some(folder) => {
                    let (data, cache) = (format!("{folder}/data"), format!("{folder}/cache"));
                    let cookies = format!("{folder}/cookies.sqlite");
                    let (data, cache) = (data.to_glib_none(), cache.to_glib_none());
                    let session = (self.webkit_network_session_new)(data.0, cache.0);
                    let manager = (self.webkit_network_session_get_cookie_manager)(session);
                    let keep = self.webkit_cookie_manager_set_persistent_storage;
                    keep(manager, cookies.to_glib_none().0, SQLITE);
                    session
                }
                None => (self.webkit_network_session_new_ephemeral)(),
            })
        };
        let cancel = self.webkit_download_cancel;
        session.connect_local("download-started", false, move |values| {
            unsafe { cancel(raw(&values[1].get::<Object>().unwrap())) };
            None
        });
        session
    }

    pub fn load(&self, view: &Widget, address: &str) {
        unsafe { (self.webkit_web_view_load_uri)(raw(view), address.to_glib_none().0) }
    }

    pub fn load_html(&self, view: &Widget, html: &str) {
        unsafe {
            (self.webkit_web_view_load_html)(raw(view), html.to_glib_none().0, ptr::null());
        }
    }

    pub fn reload(&self, view: &Widget, whole: bool) {
        let reload = match whole {
            true => self.webkit_web_view_reload_bypass_cache,
            false => self.webkit_web_view_reload,
        };
        unsafe { reload(raw(view)) }
    }

    pub fn address(&self, view: &Widget) -> Option<String> {
        unsafe { from_glib_none((self.webkit_web_view_get_uri)(raw(view))) }
    }

    pub fn title(&self, view: &Widget) -> Option<String> {
        unsafe { from_glib_none((self.webkit_web_view_get_title)(raw(view))) }
    }

    pub fn stop(&self, view: &Widget) {
        unsafe { (self.webkit_web_view_stop_loading)(raw(view)) }
    }

    /// Whether the history has a page before and after this one.
    pub fn ways(&self, view: &Widget) -> (bool, bool) {
        let (back, forward) = (
            self.webkit_web_view_can_go_back,
            self.webkit_web_view_can_go_forward,
        );
        unsafe { (from_glib(back(raw(view))), from_glib(forward(raw(view)))) }
    }

    pub fn history(&self, view: &Widget) -> Object {
        unsafe { from_glib_none((self.webkit_web_view_get_back_forward_list)(raw(view))) }
    }

    /// The page so many entries after this one, or before it, and its address.
    pub fn entry(&self, view: &Widget, delta: i32) -> Option<(Object, String)> {
        let history = self.history(view);
        let nth = self.webkit_back_forward_list_get_nth_item;
        let address = self.webkit_back_forward_list_item_get_uri;
        unsafe {
            let entry: Option<Object> = from_glib_none(nth(raw(&history), delta));
            let entry = entry?;
            let address: Option<String> = from_glib_none(address(raw(&entry)));
            Some((entry, address?))
        }
    }

    pub fn traverse(&self, view: &Widget, entry: &Object) {
        unsafe { (self.webkit_web_view_go_to_back_forward_list_item)(raw(view), raw(entry)) }
    }

    /// The number that a script of the host gives.
    pub fn evaluate(
        &self,
        view: &Widget,
        script: &'static str,
        world: Option<&'static str>,
    ) -> impl Future<Output = Option<f64>> {
        let start = self.webkit_web_view_evaluate_javascript;
        let finish = self.webkit_web_view_evaluate_javascript_finish;
        let (is_number, to_double) = (self.jsc_value_is_number, self.jsc_value_to_double);
        asynchronous(
            view.clone().upcast(),
            move |view, ready, data| unsafe {
                start(
                    view,
                    script.to_glib_none().0,
                    -1,
                    world.to_glib_none().0,
                    ptr::null(),
                    ptr::null_mut(),
                    ready,
                    data,
                );
            },
            move |view, outcome| unsafe {
                let value: Option<Object> = from_glib_full(finish(view, outcome, ptr::null_mut()));
                let value = value.filter(|v| is_number(raw(v)) != GFALSE)?;
                Some(to_double(raw(&value)))
            },
        )
    }

    /// What a view may load and which scripts of the host run in it.
    pub fn content(&self) -> Object {
        unsafe { from_glib_full((self.webkit_user_content_manager_new)()) }
    }

    /// Lift every rule of a content manager.
    pub fn release(&self, content: &Object) {
        unsafe { (self.webkit_user_content_manager_remove_all_filters)(raw(content)) }
    }

    /// Apply a list of blocking rules to what the pages of a content manager load.
    pub async fn restrict(&self, content: &Object, rules: Bytes) -> Option<()> {
        self.restrict_if(content, rules, || true).await
    }

    /// Apply the rules if they are still wanted once they are compiled.
    pub async fn restrict_if(
        &self,
        content: &Object,
        rules: Bytes,
        wanted: impl FnOnce() -> bool,
    ) -> Option<()> {
        let folder = tempfile::tempdir().ok()?;
        let path = folder.path().to_str()?;
        let store: Object = unsafe {
            from_glib_full((self.webkit_user_content_filter_store_new)(
                path.to_glib_none().0,
            ))
        };
        let start = self.webkit_user_content_filter_store_save;
        let finish = self.webkit_user_content_filter_store_save_finish;
        let filter = asynchronous(
            store,
            move |store, ready, data| unsafe {
                let name = c"offline".as_ptr();
                start(
                    store,
                    name,
                    rules.to_glib_none().0,
                    ptr::null_mut(),
                    ready,
                    data,
                );
            },
            move |store, outcome| unsafe {
                let filter = finish(store, outcome, ptr::null_mut());
                (!filter.is_null()).then_some(filter)
            },
        )
        .await?;
        unsafe {
            if wanted() {
                (self.webkit_user_content_manager_add_filter)(raw(content), filter);
            }
            (self.webkit_user_content_filter_unref)(filter);
        }
        Some(())
    }

    /// Run a script at the start of the page, in a world of its own.
    pub fn add_script(&self, content: &Object, source: &str, world: &str) {
        const TOP_FRAME: i32 = 1;
        const START: i32 = 0;
        unsafe {
            let script = (self.webkit_user_script_new_for_world)(
                source.to_glib_none().0,
                TOP_FRAME,
                START,
                world.to_glib_none().0,
                ptr::null(),
                ptr::null(),
            );
            (self.webkit_user_content_manager_add_script)(raw(content), script);
            (self.webkit_user_script_unref)(script);
        }
    }

    /// Hear the strings that a script of the world posts to `name`.
    pub fn hear(
        &self,
        content: &Object,
        name: &str,
        world: &str,
        heard: impl Fn(Bytes) + 'static,
    ) -> Option<()> {
        let (is_string, bytes) = (self.jsc_value_is_string, self.jsc_value_to_string_as_bytes);
        let signal = format!("script-message-received::{name}");
        content.connect_local(&signal, false, move |values| {
            let value = values[1].get::<Object>().ok()?;
            let text: Option<Bytes> = unsafe {
                (is_string(raw(&value)) != GFALSE).then(|| from_glib_full(bytes(raw(&value))))
            };
            text.map(&heard);
            None
        });
        let register = self.webkit_user_content_manager_register_script_message_handler;
        let (name, world) = (name.to_glib_none(), world.to_glib_none());
        unsafe { from_glib::<_, bool>(register(raw(content), name.0, world.0)) }.then_some(())
    }

    /// Receive each request that a script of the world posts to `name`, to answer it later.
    pub fn answer(
        &self,
        content: &Object,
        name: &str,
        world: &str,
        asked: impl Fn(Reply) + 'static,
    ) -> Option<()> {
        let calls = ReplyCalls {
            string: self.jsc_value_new_string_from_bytes,
            give: self.webkit_script_message_reply_return_value,
            unref: self.webkit_script_message_reply_unref,
        };
        let (keep, context) = (
            self.webkit_script_message_reply_ref,
            self.jsc_value_get_context,
        );
        let signal = format!("script-message-with-reply-received::{name}");
        content.connect_local(&signal, false, move |values| {
            let value = values[1].get::<Object>().ok()?;
            let context = unsafe { from_glib_none(context(raw(&value))) };
            let reply = unsafe { keep(g_value_get_boxed(values[2].to_glib_none().0)) };
            asked(Reply {
                reply,
                context,
                calls,
            });
            Some(true.to_value())
        });
        let register = self.webkit_user_content_manager_register_script_message_handler_with_reply;
        let (name, world) = (name.to_glib_none(), world.to_glib_none());
        unsafe { from_glib::<_, bool>(register(raw(content), name.0, world.0)) }.then_some(())
    }

    pub fn decide(&self, decision: &Object, allow: bool) {
        let answer = match allow {
            true => self.webkit_policy_decision_use,
            false => self.webkit_policy_decision_ignore,
        };
        unsafe { answer(raw(decision)) }
    }

    /// What a decision about a navigation or a new window asks.
    pub fn step(&self, decision: &Object) -> Step {
        let action = self.webkit_navigation_policy_decision_get_navigation_action;
        unsafe { self.read(action(raw(decision))) }
    }

    /// What a page asks that calls `window.open`.
    pub fn action(&self, value: &Value) -> Step {
        unsafe { self.read(g_value_get_boxed(value.to_glib_none().0)) }
    }

    unsafe fn read(&self, action: gpointer) -> Step {
        const LINK_CLICKED: i32 = 0;
        const BACK_FORWARD: i32 = 2;
        let kind = (self.webkit_navigation_action_get_navigation_type)(action);
        let request = (self.webkit_navigation_action_get_request)(action);
        let address: Option<String> = from_glib_none((self.webkit_uri_request_get_uri)(request));
        let method: Option<String> =
            from_glib_none((self.webkit_uri_request_get_http_method)(request));
        Step {
            address: address.unwrap_or_default(),
            gesture: from_glib((self.webkit_navigation_action_is_user_gesture)(action)),
            link: kind == LINK_CLICKED,
            history: kind == BACK_FORWARD,
            redirect: from_glib((self.webkit_navigation_action_is_redirect)(action)),
            get: method.is_none_or(|method| method == "GET"),
        }
    }

    /// What a decision about the answer of a server asks.
    pub fn response(&self, decision: &Object) -> Response {
        let object = raw(decision);
        unsafe {
            let request = (self.webkit_response_policy_decision_get_request)(object);
            Response {
                address: from_glib_none((self.webkit_uri_request_get_uri)(request)),
                status: (self.webkit_uri_response_get_status_code)((self
                    .webkit_response_policy_decision_get_response)(
                    object
                )),
                main: from_glib((self
                    .webkit_response_policy_decision_is_main_frame_main_resource)(
                    object
                )),
                supported: from_glib((self
                    .webkit_response_policy_decision_is_mime_type_supported)(
                    object
                )),
            }
        }
    }

    /// A context that takes a scheme of the app as a secure origin and asks `serve` for its files.
    #[cfg(feature = "guest-trial")]
    pub fn context(
        self: &std::rc::Rc<Self>,
        scheme: &str,
        serve: impl Fn(&Request) + 'static,
    ) -> Object {
        type Serve = Box<dyn Fn(Obj)>;
        unsafe extern "C" fn call(request: Obj, serve: gpointer) {
            (*serve.cast::<Serve>())(request);
        }
        unsafe extern "C" fn free(serve: gpointer) {
            drop(Box::from_raw(serve.cast::<Serve>()));
        }
        let webkit = self.clone();
        let serve: Serve = Box::new(move |request| {
            serve(&Request {
                webkit: webkit.clone(),
                request: unsafe { from_glib_none(request) },
            });
        });
        unsafe {
            let context: Object = from_glib_full((self.webkit_web_context_new)());
            let security = (self.webkit_web_context_get_security_manager)(raw(&context));
            let scheme = scheme.to_glib_none();
            (self.webkit_security_manager_register_uri_scheme_as_secure)(security, scheme.0);
            (self.webkit_security_manager_register_uri_scheme_as_cors_enabled)(security, scheme.0);
            (self.webkit_web_context_register_uri_scheme)(
                raw(&context),
                scheme.0,
                call,
                Box::into_raw(Box::new(serve)).cast(),
                free,
            );
            context
        }
    }
}

/// A script that waits for the app. WebKit takes an answer as no act of the person, which it
/// does take a script of the host for.
pub struct Reply {
    reply: gpointer,
    context: Object,
    calls: ReplyCalls,
}

#[derive(Clone, Copy)]
struct ReplyCalls {
    string: unsafe extern "C" fn(Obj, *mut GBytes) -> Obj,
    give: unsafe extern "C" fn(gpointer, Obj),
    unref: unsafe extern "C" fn(gpointer),
}

impl Reply {
    pub fn give(self, text: &str) {
        unsafe {
            let text = Bytes::from(text.as_bytes());
            let string = (self.calls.string)(raw(&self.context), text.to_glib_none().0);
            let string: Object = from_glib_full(string);
            (self.calls.give)(self.reply, raw(&string));
        }
    }
}

impl Drop for Reply {
    fn drop(&mut self) {
        unsafe { (self.calls.unref)(self.reply) }
    }
}

/// A request for a file under the scheme of the app.
#[cfg(feature = "guest-trial")]
pub struct Request {
    webkit: std::rc::Rc<WebKit>,
    request: Object,
}

#[cfg(feature = "guest-trial")]
impl Request {
    /// The address of a `GET`.
    pub fn address(&self) -> Option<String> {
        let (web, request) = (&self.webkit, raw(&self.request));
        unsafe {
            let method: Option<String> =
                from_glib_none((web.webkit_uri_scheme_request_get_http_method)(request));
            method.filter(|method| method == "GET")?;
            from_glib_none((web.webkit_uri_scheme_request_get_uri)(request))
        }
    }

    pub fn refuse(&self) {
        let error: Error = Error::new(gio::IOErrorEnum::NotFound, "Unknown page asset");
        let error: Stash<*const GError, _> = error.to_glib_none();
        let finish = self.webkit.webkit_uri_scheme_request_finish_error;
        unsafe { finish(raw(&self.request), error.0.cast_mut()) }
    }

    pub fn finish(&self, body: &[u8], mime: &str, headers: &[(&str, &str)]) {
        const RESPONSE_HEADERS: i32 = 1;
        let web = &self.webkit;
        let stream = gio::MemoryInputStream::from_bytes(&Bytes::from(body));
        let stream = stream.upcast_ref::<gio::InputStream>();
        unsafe {
            let response =
                (web.webkit_uri_scheme_response_new)(stream.to_glib_none().0, body.len() as i64);
            let response: Object = from_glib_full(response);
            let list = (web.soup_message_headers_new)(RESPONSE_HEADERS);
            for (name, value) in headers {
                let (name, value) = (name.to_glib_none(), value.to_glib_none());
                (web.soup_message_headers_append)(list, name.0, value.0);
            }
            // The response takes the list.
            (web.webkit_uri_scheme_response_set_http_headers)(raw(&response), list);
            let mime = mime.to_glib_none();
            (web.webkit_uri_scheme_response_set_content_type)(raw(&response), mime.0);
            (web.webkit_uri_scheme_response_set_status)(raw(&response), 200, c"OK".as_ptr());
            let finish = web.webkit_uri_scheme_request_finish_with_response;
            finish(raw(&self.request), raw(&response));
        }
    }
}

/// Wait for a call of the library that reports its end to a callback.
fn asynchronous<T: 'static>(
    object: Object,
    start: impl FnOnce(Obj, Ready, gpointer),
    finish: impl FnOnce(Obj, Outcome) -> Option<T> + 'static,
) -> impl Future<Output = Option<T>> {
    type Finish = Box<dyn FnOnce(Obj, Outcome)>;
    unsafe extern "C" fn ready(object: Obj, outcome: Outcome, finish: gpointer) {
        (*Box::from_raw(finish.cast::<Finish>()))(object, outcome);
    }
    let (send, result) = oneshot::channel();
    let finish: Finish = Box::new(move |object, outcome| {
        let _ = send.send(finish(object, outcome));
    });
    start(
        raw(&object),
        Some(ready),
        Box::into_raw(Box::new(finish)).cast(),
    );
    async move { result.await.ok().flatten() }
}
