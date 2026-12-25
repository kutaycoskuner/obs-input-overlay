# gh-pages: the download page of OBS Input Overlay

This branch holds only the website at **https://kutaycoskuner.github.io/obs-input-overlay**. The addon's code is on `main`; this branch shares no history with it.

## Files

- `index.html`: the page
- `style.css`: its look, in the colors of the parchment theme
- `page.js`: points the download buttons at the newest release's files, matched by the end of their names (`-win-x64-setup.exe`, `-win-x64-portable.zip`), and runs the bar at the bottom left
- `parchment-full.webp`, `minimal.webp`, `parchment.webp`, `starfield.webp`: pictures of the overlay
- `favicon.svg`: the browser tab's icon
- `.nojekyll`: tells GitHub Pages to serve the files as they are

## Updating

A new release needs no change here: the page reads the newest one when it loads.

- **Coffee link:** `SUPPORT_URL` at the top of `page.js`. While it is empty, the cup isn't shown.
- **Pictures:** take new ones when a theme changes.

In the main project, the branch is checked out in `.pages/` (a git worktree):

```powershell
git -C .pages add -A
git -C .pages commit -m "<what changed>"
git -C .pages push -u origin gh-pages
```

GitHub Pages publishes each push (Settings > Pages: Deploy from a branch, `gh-pages`, `/ (root)`).
