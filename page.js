// ----------------------------------------------------------------------------------------
//   author          : Kutay Coskuner
//   ai-contributors : Claude Opus 5.6 (claude-opus-5-6)
//   last update     : 2026-12-25
//   disclaimer      : Provided as is, without warranty of any kind; use at your own risk.
//                     Check outputs before relying on them.
// ----------------------------------------------------------------------------------------
// page.js -- points the download buttons at the newest release's files, and runs the bar at
// the bottom left.
//
// Asks GitHub's API for the latest release, then gives every link with a data-suffix the
// file whose name ends with it (named in scripts/tasks.py on main) and shows its size; the
// bar shows the version and its date. Without an answer (offline, rate limit, no release yet)
// the links stay on the releases page, so every button still leads somewhere.

const SUPPORT_URL = "https://ko-fi.com/lichzelg"; // the coffee cup's address; empty: no cup
const LATEST_URL = "https://api.github.com/repos/kutaycoskuner/obs-input-overlay/releases/latest";

const barText = document.getElementById("bar-text");
let restingText = ""; // shown while the mouse is on no icon

/** The icon's name takes the version's place while the mouse or the keyboard is on it. */
function setUpBar() {
    const support = document.getElementById("support");
    if (SUPPORT_URL) {
        support.href = SUPPORT_URL;
        support.hidden = false;
    }
    for (const link of document.querySelectorAll(".bar a")) {
        const show = () => { barText.textContent = link.getAttribute("aria-label"); };
        const rest = () => { barText.textContent = restingText; };
        link.addEventListener("mouseenter", show);
        link.addEventListener("focus", show);
        link.addEventListener("mouseleave", rest);
        link.addEventListener("blur", rest);
    }
}

async function showLatestRelease() {
    const response = await fetch(LATEST_URL, { headers: { Accept: "application/vnd.github+json" } });
    if (!response.ok)
        return;  // the links keep pointing at the releases page
    const release = await response.json();

    for (const link of document.querySelectorAll("a[data-suffix]")) {
        const asset = release.assets.find(a => a.name.endsWith(link.dataset.suffix));
        if (!asset)
            continue;
        link.href = asset.browser_download_url;
        link.querySelector(".size").textContent = `${(asset.size / 1e6).toFixed(1)} MB`;
    }

    const before = restingText;
    restingText = `v${release.tag_name.replace(/^v/, "")} \u00b7 last update ${release.published_at.slice(0, 10)}`;
    if (barText.textContent === before)
        barText.textContent = restingText;
}

setUpBar();
showLatestRelease().catch(() => { /* network error: the fallback links stay */ });
