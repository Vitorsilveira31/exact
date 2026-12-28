use super::*;

/// Horizontal and vertical position, visible share and ability to scroll.
const PROPERTIES: [UIA_PROPERTY_ID; 6] = [
    UIA_ScrollHorizontalScrollPercentPropertyId,
    UIA_ScrollVerticalScrollPercentPropertyId,
    UIA_ScrollHorizontalViewSizePropertyId,
    UIA_ScrollVerticalViewSizePropertyId,
    UIA_ScrollHorizontallyScrollablePropertyId,
    UIA_ScrollVerticallyScrollablePropertyId,
];

/// Tells the index of a property and its value, where 1 is true.
#[windows_core::implement(IUIAutomationPropertyChangedEventHandler)]
struct Changes(std::sync::mpsc::Sender<(usize, f64)>);

impl IUIAutomationPropertyChangedEventHandler_Impl for Changes_Impl {
    fn HandlePropertyChangedEvent(
        &self,
        _: windows_core::Ref<IUIAutomationElement>,
        property: UIA_PROPERTY_ID,
        value: &windows::Win32::System::Variant::VARIANT,
    ) -> Result<()> {
        let at = PROPERTIES.iter().position(|&p| p == property).unwrap();
        let value = match at {
            4.. => u8::from(bool::try_from(value)?).into(),
            _ => f64::try_from(value)?,
        };
        let _ = self.0.send((at, value));
        Ok(())
    }
}

/// The next changes, in the order of `PROPERTIES`.
fn told(changes: &std::sync::mpsc::Receiver<(usize, f64)>, count: usize) -> Vec<(usize, f64)> {
    let next = |_| changes.recv_timeout(LIMIT).ok();
    let mut told: Vec<_> = (0..count).map_while(next).collect();
    told.sort_by_key(|change| change.0);
    told
}

#[test]
#[ignore = "requires a signed-in Windows session for UI Automation"]
fn seeded_scroll_moves_only_the_requested_pane_and_axes() -> Result<()> {
    const PAGE: &str = r#"component App:
  view:
    column align-items="start":
      scroll aria-label="Map" width=200 height=100 overflow-x="auto" overflow-y="auto":
        box width=400 height=400 flex-shrink=0
      scroll aria-label="Notes" width=200 height=100:
        column width=200 height=200 flex-shrink=0:
          text "First"
          box height=120
          text "Last"
"#;
    unsafe fn check(desktop: &HSTRING, program: &Path) -> Result<()> {
        let window = Window::open_dev(desktop, program)?;
        let pane = until("Map", || window.find("Map"));
        let map: IUIAutomationScrollPattern = pane.GetCurrentPatternAs(UIA_ScrollPatternId)?;
        assert!(map.CurrentHorizontallyScrollable()?.as_bool());
        assert!(map.CurrentVerticallyScrollable()?.as_bool());
        assert_eq!(map.CurrentHorizontalViewSize()?, 50.);
        assert_eq!(map.CurrentVerticalViewSize()?, 25.);
        let notes: IUIAutomationScrollPattern = window.pattern("Notes", UIA_ScrollPatternId);
        assert!(!notes.CurrentHorizontallyScrollable()?.as_bool());
        assert_eq!(
            notes.CurrentHorizontalScrollPercent()?,
            UIA_ScrollPatternNoScroll
        );
        assert_eq!(notes.CurrentHorizontalViewSize()?, 100.);
        assert!(window.find("Last").unwrap().CurrentIsOffscreen()?.as_bool());
        assert!(notes.SetScrollPercent(10., 100.).is_err());
        assert!(notes
            .Scroll(ScrollAmount_SmallIncrement, ScrollAmount_LargeIncrement)
            .is_err());
        assert!(map.SetScrollPercent(f64::NAN, 10.).is_err());
        assert!(map.SetScrollPercent(50., 101.).is_err());

        let (tx, rx) = std::sync::mpsc::channel();
        let changes: IUIAutomationPropertyChangedEventHandler = Changes(tx).into();
        window.client.AddPropertyChangedEventHandlerNativeArray(
            &pane,
            TreeScope_Element,
            None,
            &changes,
            &PROPERTIES,
        )?;
        map.SetScrollPercent(50., 100.)?;
        let told = told(&rx, 2);
        window
            .client
            .RemovePropertyChangedEventHandler(&pane, &changes)?;
        assert_eq!(told, [(0, 50.), (1, 100.)]);
        assert_eq!(map.CurrentHorizontalScrollPercent()?, 50.);
        assert_eq!(notes.CurrentVerticalScrollPercent()?, 0.);
        map.Scroll(ScrollAmount_SmallIncrement, ScrollAmount_LargeDecrement)?;
        until("line and page", || {
            let x = map.CurrentHorizontalScrollPercent().ok()?;
            let y = map.CurrentVerticalScrollPercent().ok()?;
            (x > 50. && x < 100. && y > 0. && y < 100.).then_some(())
        });
        map.Scroll(ScrollAmount_LargeDecrement, ScrollAmount_NoAmount)?;
        until("left edge", || {
            (map.CurrentHorizontalScrollPercent().ok()? == 0.).then_some(())
        });
        notes.SetScrollPercent(UIA_ScrollPatternNoScroll, 100.)?;
        until("last line visible", || {
            let last = window.find("Last")?;
            (!last.CurrentIsOffscreen().ok()?.as_bool()).then_some(())
        });
        window.close()
    }
    packaged(env!("CARGO_BIN_EXE_exact-windows-plain"), PAGE, check)
}

#[test]
#[ignore = "requires a signed-in Windows session for UI Automation"]
fn seeded_empty_pane_keeps_its_scroll_pattern() -> Result<()> {
    const PAGE: &str = r#"component App:
  state full = true
  action toggle:
    full = !full
  view:
    column align-items="start":
      button press=toggle:
        text "Toggle"
      text `Full ${full}`
      scroll aria-label="Items" width=200 height=100 overflow-x="auto" overflow-y="auto":
        if full:
          box width=400 height=400 flex-shrink=0
"#;
    unsafe fn check(desktop: &HSTRING, program: &Path) -> Result<()> {
        let window = Window::open_dev(desktop, program)?;
        let pane = until("Items", || window.find("Items"));
        let scroll: IUIAutomationScrollPattern = pane.GetCurrentPatternAs(UIA_ScrollPatternId)?;
        let toggle: IUIAutomationInvokePattern = window.pattern("Toggle", UIA_InvokePatternId);
        assert_eq!(scroll.CurrentVerticalViewSize()?, 25.);
        let (tx, rx) = std::sync::mpsc::channel();
        let changes: IUIAutomationPropertyChangedEventHandler = Changes(tx).into();
        window.client.AddPropertyChangedEventHandlerNativeArray(
            &pane,
            TreeScope_Element,
            None,
            &changes,
            &PROPERTIES,
        )?;
        toggle.Invoke()?;
        window.shows("Full false");
        assert_eq!(
            scroll.CurrentVerticalScrollPercent()?,
            UIA_ScrollPatternNoScroll
        );
        assert_eq!(
            scroll.CurrentHorizontalScrollPercent()?,
            UIA_ScrollPatternNoScroll
        );
        assert_eq!(scroll.CurrentHorizontalViewSize()?, 100.);
        assert_eq!(scroll.CurrentVerticalViewSize()?, 100.);
        assert!(!scroll.CurrentHorizontallyScrollable()?.as_bool());
        assert!(!scroll.CurrentVerticallyScrollable()?.as_bool());
        let _: IUIAutomationScrollPattern = pane.GetCurrentPatternAs(UIA_ScrollPatternId)?;
        let none = UIA_ScrollPatternNoScroll;
        let empty = [none, none, 100., 100., 0., 0.];
        assert!(told(&rx, 6).into_iter().eq(empty.into_iter().enumerate()));
        toggle.Invoke()?;
        window.shows("Full true");
        let restored = told(&rx, 6);
        window
            .client
            .RemovePropertyChangedEventHandler(&pane, &changes)?;
        let full = [0., 0., 50., 25., 1., 1.];
        assert!(restored.into_iter().eq(full.into_iter().enumerate()));
        assert_eq!(scroll.CurrentVerticalViewSize()?, 25.);
        assert_eq!(scroll.CurrentHorizontalViewSize()?, 50.);
        scroll.SetScrollPercent(100., 100.)?;
        until("restored pane scrolls", || {
            (scroll.CurrentVerticalScrollPercent().ok()? == 100.).then_some(())
        });
        window.close()
    }
    packaged(env!("CARGO_BIN_EXE_exact-windows-plain"), PAGE, check)
}
