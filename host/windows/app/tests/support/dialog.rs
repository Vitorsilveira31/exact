use super::*;

#[windows_core::implement(IUIAutomationEventHandler)]
struct Events(std::sync::mpsc::Sender<UIA_EVENT_ID>);

impl IUIAutomationEventHandler_Impl for Events_Impl {
    fn HandleAutomationEvent(
        &self,
        _: windows_core::Ref<IUIAutomationElement>,
        id: UIA_EVENT_ID,
    ) -> Result<()> {
        let _ = self.0.send(id);
        Ok(())
    }
}

#[test]
#[ignore = "requires a signed-in Windows session for UI Automation"]
fn seeded_window_pattern_closes_only_the_modal_dialog() -> Result<()> {
    const PAGE: &str = r#"component App:
  state first = true
  action stack:
    showModal("under")
    showModal("ask")
  action dismiss:
    close("under")
  action guard:
    if first:
      first = false
      preventDefault()
  view:
    column:
      input aria-label="Name"
      button "Ask" command="show-modal" commandfor="ask"
      button "Stack" press=stack
      column role="dialog" aria-label="Options":
        button "Open lower" command="show-modal" commandfor="under"
      dialog id="under" aria-label="Under":
        button "Cover" command="show-modal" commandfor="ask"
      dialog id="ask" aria-label="Confirm" cancel=guard:
        text (first ? "Ready" : "Try again")
        button "Done" command="close" commandfor="ask"
        button "Dismiss lower" press=dismiss
"#;
    unsafe fn check(desktop: &HSTRING, program: &Path) -> Result<()> {
        let window = Window::open_dev(desktop, program)?;
        let (tx, rx) = std::sync::mpsc::channel();
        let listener: IUIAutomationEventHandler = Events(tx).into();
        let events = [
            UIA_Window_WindowOpenedEventId,
            UIA_Window_WindowClosedEventId,
        ];
        for event in events {
            window.client.AddAutomationEventHandler(
                event,
                &window.root,
                TreeScope_Subtree,
                None,
                &listener,
            )?;
        }
        let next = || rx.recv_timeout(Duration::from_secs(8)).unwrap();
        let [opened, closed] = events;

        let options = until("Options", || window.find("Options"));
        assert_eq!(options.CurrentControlType()?, UIA_WindowControlTypeId);
        assert!(options.GetCurrentPattern(UIA_WindowPatternId).is_err());

        window.press("Ask")?;
        let dialog: IUIAutomationWindowPattern = window.pattern("Confirm", UIA_WindowPatternId);
        assert_eq!(next(), opened);
        assert!(dialog.CurrentIsModal()?.as_bool());
        assert!(!dialog.CurrentCanMaximize()?.as_bool());
        assert!(!dialog.CurrentCanMinimize()?.as_bool());
        assert!(!dialog.CurrentIsTopmost()?.as_bool());
        assert_eq!(dialog.CurrentWindowVisualState()?, WindowVisualState_Normal);
        assert_eq!(
            dialog.CurrentWindowInteractionState()?,
            WindowInteractionState_ReadyForUserInteraction
        );
        assert!(dialog.WaitForInputIdle(0)?.as_bool());
        assert!(dialog
            .SetWindowVisualState(WindowVisualState_Maximized)
            .is_err());
        let done = window.find("Done").unwrap();
        assert!(done.GetCurrentPattern(UIA_WindowPatternId).is_err());
        dialog.Close()?;
        window.shows("Try again");
        dialog.Close()?;
        window.shows("Ask");
        assert_eq!(next(), closed);

        window.press("Stack")?;
        window.shows("Confirm");
        assert_eq!(next(), opened);
        window.press("Done")?;
        window.shows("Under");
        assert_eq!(next(), closed);
        assert_eq!(next(), opened);
        window.press("Cover")?;
        window.shows("Confirm");
        assert_eq!(next(), opened);
        window.press("Done")?;
        window.shows("Under");
        assert_eq!(next(), closed);
        let under: IUIAutomationWindowPattern = window.pattern("Under", UIA_WindowPatternId);
        under.Close()?;
        window.shows("Ask");
        assert_eq!(next(), closed);

        window.press("Open lower")?;
        assert_eq!(next(), opened);
        window.press("Cover")?;
        assert_eq!(next(), opened);
        let top: IUIAutomationWindowPattern = window.pattern("Confirm", UIA_WindowPatternId);
        window.press("Dismiss lower")?;
        assert_eq!(next(), closed);
        top.Close()?;
        window.shows("Ask");
        assert_eq!(next(), closed);

        for event in events {
            window
                .client
                .RemoveAutomationEventHandler(event, &window.root, &listener)?;
        }
        window.press("Ask")?;
        window.shows("Confirm");
        assert_eq!(
            dialog.Close().unwrap_err().code().0 as u32,
            UIA_E_ELEMENTNOTAVAILABLE
        );
        window.press("Done")?;
        window.shows("Ask");
        window.close()
    }
    packaged(env!("CARGO_BIN_EXE_exact-windows-standard"), PAGE, check)
}
