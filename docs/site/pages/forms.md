# Keep a form, and only for its person

People lose what they typed when they reload the page or go Back. Then somebody else signs in on the same device and finds the last person's text in the form. Both have one cause: the form's state is in the root component, which starts again on a reload and stays when the person leaves.

| Where the state is | Reload, Back and Forward on the web | Another item, or the next person | Closing the app |
| --- | --- | --- | --- |
| The root component | A reload loses it | Still there | Lost |
| [The form's own screen](#give-the-form-its-own-screen) | Kept | Starts empty | Lost |
| [A `persist` record with its owner](#keep-a-form-after-the-app-closes) | Kept | Starts empty | Kept |

**Does the app have a password field?** On the web, one field for a password, a one-time code or a card number, or one with `autocomplete="off"`, switches off what the browser keeps for every screen of the app. `exact check web` and `exact build web` then warn with `web.kept-values-disabled`, and name a screen and the field. Give the form its own screen all the same, and keep its text in the record with its owner.

For a field that takes a price, see how to [read an amount of money](controls.md#read-an-amount-of-money).

## Give the form its own screen

Make the form a [route](contract.md#routes-and-overlays) and declare its state in the component that draws it. Each visit has its own state, so there is nothing to clear between two items or two people.

```contract
type Fault = {
  id: string,
  title: string,
}

fn faults() -> Fault[] = [Fault(id="1", title="Tap drips"), Fault(id="2", title="Sink leaks")]

routes nav:
  reports "/" Reports:
    when signedIn else redirect login
    report "/report/:id" Report
    new "/new" NewReport
  login "/login" Login
  notfound render=build

component App:
  state me = "" persist
  derive signedIn = me != ""
  provide:
    me
    signIn
    signOut
  action signIn(name: string):
    me = name
    nav = reset(nav, path("reports"))
  action signOut:
    me = ""
    nav = reset(nav, path("login"))
  action follow(url: string):
    nav = go(nav, url)
  view:
    main navigationKey=`${top(nav).id}` navigate=follow width="100%" height="100%":
      outlet

component Login:
  inject:
    signIn: action(string)
  state name = ""
  view:
    column gap=8 padding=16:
      h1 "Sign in"
      input bind=name aria-label="Name" testId="name"
      button "Sign in" press=signIn(name) disabled=(name == "") testId="sign-in"

component Reports:
  inject:
    me: string
    signOut: action()
  view:
    column gap=8 padding=16:
      h1 `Reports of ${me}`
      link "New report" href=path("new") testId="new"
      for f in faults() key=f.id:
        link f.title href=path("report", f.id) testId=`report-${f.id}`
      button "Sign out" press=signOut testId="sign-out"

component Report(id: string):
  state message = ""
  action leave:
    nav = back(nav)
  view:
    column gap=8 padding=16:
      h1 `Report ${id}`
      input bind=message aria-label="Message" testId="message"
      button "Back" press=leave testId="back"

component NewReport:
  state summary = ""
  state details = ""
  action leave:
    nav = back(nav)
  view:
    column gap=8 padding=16:
      h1 "New report"
      input bind=summary aria-label="Summary" testId="summary"
      textarea bind=details aria-label="Details" testId="details"
      button "Back" press=leave testId="back"
```

- **Reload and the browser's Back.** The browser keeps the state of each screen with the tab's history. A reload shows the form with its text, and Back followed by Forward does too. A new tab starts empty.
- **Another item.** A message typed for report 1 is gone from report 2, because each opens a visit of its own.
- **Sign-out.** Clear the saved name or token and call `reset` in the same action. A resource of the root that is asked with either [needs a `when`](sign-in.md#show-screens-only-to-signed-in-people), or the next person sees its last answer. `reset` ends every visit. A page that loads again after it, by a reload, the browser's Back or a reopened tab, has empty fields, even after the next person signs in. The address stays, with its path and query, so keep private text out of it. If a session can end without `reset`, for example because it expires, call `reset` when somebody signs in too.
- **An open window.** Another window or tab of the app that is open at the sign-out can keep its text. So can a page that the browser holds in memory while the tab shows another site. On a shared computer, close the app's other windows and tabs when you sign out.

A form of several steps needs a route for each step, or the browser's Back leaves the app in the middle of it. Steps switched by a state get the `lower-screen-by-state` warning.

## Keep a form after the app closes

A screen's state ends with the app. To bring a form back at the next launch, on every host, keep it in a [`persist`](data.md#save-a-small-value) state of the root. Unless the app [saves its values for each account](data.md#save-a-small-value), such a state has no owner of its own. Write the person's name or ID into the record, and show the record only to that person:

```contract
type Draft = {
  by: string,
  summary: string,
  details: string,
}

routes nav:
  reports "/" Reports:
    summary "/new" Summary:
      details "/new/details" Details
  notfound render=build

component App:
  state me = "" persist
  state kept = Draft(by="", summary="", details="") persist
  derive draft = kept.by == me ? kept : Draft(by=me, summary="", details="")
  provide:
    me
    draft
    write
    signIn
    signOut
  action write(d: Draft):
    kept = d
  action signIn(name: string):
    me = name
  action signOut:
    me = ""
    kept = Draft(by="", summary="", details="")
    nav = reset(nav, path("reports"))
  action follow(url: string):
    nav = go(nav, url)
  view:
    main navigationKey=`${top(nav).id}` navigate=follow width="100%" height="100%":
      outlet

component Reports:
  inject:
    me: string
    signIn: action(string)
    signOut: action()
  view:
    column gap=8 padding=16:
      h1 "Reports"
      if me == "":
        button "Sign in as Kit" press=signIn("Kit") testId="kit"
        button "Sign in as Oren" press=signIn("Oren") testId="oren"
      else:
        link `New report by ${me}` href=path("summary") testId="new"
        button "Sign out" press=signOut testId="sign-out"

component Summary:
  inject:
    draft: Draft
    write: action(Draft)
  action type(v: string):
    write(draft with { summary: v })
  view:
    column gap=8 padding=16:
      h1 "What is wrong?"
      input value=draft.summary input=type aria-label="Summary" testId="summary"
      link "Next" href=path("details") testId="next"

component Details:
  inject:
    draft: Draft
    write: action(Draft)
  action type(v: string):
    write(draft with { details: v })
  view:
    column gap=8 padding=16:
      h1 "Anything else?"
      textarea value=draft.details input=type aria-label="Details" testId="details"
```

- **Another person gets an empty form,** also when an action forgets to clear the record.
- **Sign-out should still clear it.** Until then the text stays on the device, where others can read it in the browser's storage.
- **For a form about one item,** add the item's ID to the record and compare it too.
- **Clear the record after sending,** as in `signOut`.
- **The steps of a form share the record,** so the last step can send every answer, and Back shows an earlier one.
- **Browser tabs share it.** What a person types in one tab appears in the others. For a text that is still to be sent, see [Send text as a person types](data.md#send-text-as-a-person-types).

The same record keeps a place that a person must not lose, such as a number in a queue. A visitor without an account has no name to compare, so give the screen a button that clears the record for the next visitor.

An app that uses [Exact's sign-in on the web](sign-in.md#sign-in-on-the-web) keeps each form only while the page is open, and `exact build web` refuses `persist` in it if it has routes.

## Test it

`reload` opens the app again on the same storage, as a new launch does. This test passes with the second example:

```contract-test
test "a form survives a relaunch and is only for its person":
  tap "kit"
  tap "new"
  clock settle
  type "summary" "Tap drips"
  reload
  tap "new"
  clock settle
  expect text "summary" == "Tap drips"
  back
  clock settle
  tap "sign-out"
  tap "oren"
  tap "new"
  clock settle
  expect text "summary" == ""
```

A test's `reload` keeps no state of a screen. To check a reload of the first example, type in the form in a browser and reload the page.
