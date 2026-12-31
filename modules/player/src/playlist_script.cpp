#include "playlist_script.h"

namespace to_me_my_music::player {

const wchar_t playlist_script[] = LR"JS(
(() => {
    if (window !== window.top || location.hostname !== 'www.youtube.com' || location.pathname !== '/playlist') return;
    const host = window.chrome.webview;
    const playlist = new URLSearchParams(location.search).get('list');
    const videos = new Map();  // IDs by their position in the playlist
    let changedAt = performance.now();
    let listed = 0;

    // Links to the playlist's own videos give their position, unlike suggestions.
    const collect = () => {
        const before = videos.size;
        for (const link of document.querySelectorAll('a[href*="index="]')) {
            const query = new URL(link.href).searchParams;
            const id = query.get('v') || '';
            const position = Number(query.get('index'));
            if (query.get('list') === playlist && position > 0 && /^[\w-]{11}$/.test(id)) videos.set(position, id);
        }
        if (videos.size !== before) changedAt = performance.now();
    };
    const readListed = () => {
        const text = JSON.stringify(window.ytInitialData || {});
        const found = text.match(/"numVideosText":\{"runs":\[\{"text":"([\d.,]+)"/)
            || text.match(/"content":"([\d.,]+) videos?"/);
        return found ? Number(found[1].replace(/\D/g, '')) : 0;
    };
    // How long to wait for more videos, in milliseconds
    const patience = () => {
        if (videos.size === 0) return 60000;
        if (listed === 0) return 6000;
        return videos.size < listed ? 10000 : 0;
    };
    const finish = () => {
        clearInterval(timer);
        if (videos.size === 0) {
            host.postMessage('failed:This playlist couldn\'t be read. It may be private, deleted or empty.');
            return;
        }
        const ids = [...videos.keys()].sort((first, second) => first - second).map(position => videos.get(position));
        const title = document.title.replace(/ - YouTube$/, '');
        host.postMessage('playlist:' + listed + ':' + ids.join(',') + ':' + title);
    };
    // The page loads more videos each time its end is reached.
    const timer = setInterval(() => {
        if (!document.body) return;
        listed = listed || readListed();
        collect();
        if (performance.now() - changedAt >= patience()) finish();
        else window.scrollTo(0, document.documentElement.scrollHeight);
    }, 500);
})();
)JS";

} // namespace to_me_my_music::player
