//! Ask for the user name and password of a password sign-in (LLP 1231.000 D24).
use super::*;
use exact_auth_oauth::Credentials;
use gtk4::{gdk, gio, Align, Button, Entry, Label, Orientation, PasswordEntry};

pub(super) type Reply = Sender<Result<Proof, AuthError>>;

/// Show the sheet over `parent`. Closing it, or `cancel`, answers that the person cancelled.
/// `service` is the address that receives the password.
pub(super) fn show(
    parent: &Window,
    name: &str,
    service: &str,
    cancel: gio::Cancellable,
    reply: Reply,
) -> Window {
    let sheet = Window::builder()
        .title(format!("Sign in to {name}"))
        .transient_for(parent)
        .destroy_with_parent(true)
        .modal(true)
        .resizable(false)
        .build();
    let column = gtk4::Box::builder()
        .orientation(Orientation::Vertical)
        .spacing(6)
        .margin_top(18)
        .margin_bottom(18)
        .margin_start(18)
        .margin_end(18)
        .width_request(320)
        .build();
    let user = Entry::builder().activates_default(true).build();
    let password = PasswordEntry::builder()
        .activates_default(true)
        .show_peek_icon(true)
        .build();
    let label = |text: &str, field: &gtk4::Widget| {
        let label = Label::with_mnemonic(text);
        label.set_halign(Align::Start);
        label.set_mnemonic_widget(Some(field));
        column.append(&label);
        column.append(field);
    };
    label("_User name", user.upcast_ref());
    label("_Password", password.upcast_ref());
    let service = Label::builder()
        .label(format!("Sent to {service}"))
        .halign(Align::Start)
        .wrap(true)
        .css_classes(["dim-label"])
        .build();
    column.append(&service);
    let buttons = gtk4::Box::builder()
        .spacing(6)
        .halign(Align::End)
        .margin_top(12)
        .build();
    let close = Button::with_label("Cancel");
    let submit = Button::builder()
        .label("Sign in")
        .css_classes(["suggested-action"])
        .sensitive(false)
        .build();
    buttons.append(&close);
    buttons.append(&submit);
    column.append(&buttons);
    sheet.set_child(Some(&column));
    sheet.set_default_widget(Some(&submit));

    let ready = {
        let (user, password) = (user.downgrade(), password.downgrade());
        let submit = submit.downgrade();
        move || {
            if let (Some(user), Some(password), Some(submit)) =
                (user.upgrade(), password.upgrade(), submit.upgrade())
            {
                submit.set_sensitive(!user.text().is_empty() && !password.text().is_empty());
            }
        }
    };
    let changed = ready.clone();
    user.connect_changed(move |_| ready());
    password.connect_changed(move |_| changed());

    let reply = Rc::new(RefCell::new(Some(reply)));
    let answer = reply.clone();
    let (typed_user, typed_password) = (user.downgrade(), password.downgrade());
    let window = sheet.downgrade();
    submit.connect_clicked(move |_| {
        if let (Some(user), Some(password), Some(reply)) = (
            typed_user.upgrade(),
            typed_password.upgrade(),
            answer.take(),
        ) {
            let _ = reply.send(Ok(Proof::Password(Credentials {
                username: user.text().into(),
                password: password.text().into(),
            })));
        }
        if let Some(window) = window.upgrade() {
            window.close();
        }
    });
    let window = sheet.downgrade();
    let dismiss = move || {
        if let Some(window) = window.upgrade() {
            window.close();
        }
    };
    let (escape, cancelled) = (dismiss.clone(), dismiss.clone());
    close.connect_clicked(move |_| dismiss());
    let keys = gtk4::EventControllerKey::new();
    keys.connect_key_pressed(move |_, key, _, _| {
        if key != gdk::Key::Escape {
            return glib::Propagation::Proceed;
        }
        escape();
        glib::Propagation::Stop
    });
    sheet.add_controller(keys);
    sheet.connect_close_request(move |_| {
        if let Some(reply) = reply.take() {
            let _ = reply.send(Err(AuthError::AccessDenied));
        }
        glib::Propagation::Proceed
    });
    glib::MainContext::default().spawn_local(async move {
        cancel.future().await;
        cancelled();
    });
    sheet.present();
    sheet
}
