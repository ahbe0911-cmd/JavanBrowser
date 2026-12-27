# Changelog

## 1.4.0 preview
- Render the local service sidebar as an Alloy view beside one Chrome view.
- Add an on-demand, session-specific extensions window with the native Chrome toolbar.
- Add Chrome print, full-document and viewport PNG, monitor snapshot, crop and silent H.264 recording.
- Load only visible service groups and coalesce typing events for the 59-entry catalog.
- Check stable immutable GitHub installer releases in a separate process, including the bundled CEF engine.
- Exercise sidebar readiness, extension manager navigation and PNG generation on a clean Windows runner.
- Test synthetic H.264 output and updater validation without a live recording or installation.

## 1.2.0
- Maximize the browser window on startup.
- Keep a persistent right-side services panel while websites load in the main content view.
- Add a Google-first start page with direct URL detection.
- Replace the crowded home layout with vertical category groups and refined service cards.
- Bundle the official Vazirmatn web and desktop fonts.
- Separate CEF root cache and browser cache paths.
- Track multiple BrowserViews safely and avoid quitting the global CEF loop while another window remains open.
- No extension management UI in this phase.

## 1.1.0
- Rebuilt the Persian RTL start page with a responsive visual system.
- Added category filtering, quick search, editable shortcuts and favorites.
- Added recent sites, operator notes and JSON backup/restore.
- Improved dark/light theme and local persistence.

## 1.0.0
- Initial CEF-based Windows browser and customer-session isolation.
- First Persian dashboard and Windows packaging workflow.
