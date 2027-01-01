#include "mix_script.h"

namespace to_me_my_music::player {

const wchar_t mix_script[] = LR"JS(
(() => {
    if (window !== window.top || location.hostname !== 'www.youtube.com' || location.pathname !== '/watch') return;
    const settings = new URLSearchParams(location.search);
    const wanted = Number(settings.get('to_me_my_music_mix'));
    if (!(wanted > 0)) return;
    const host = window.chrome.webview;
    const first = settings.get('v');
    const videos = new Map([[first, '']]);  // With their channels
    let title = '';

    // The songs that YouTube lists beside a video in the mix
    const readPart = async video => {
        const address = '/watch?v=' + video + '&list=' + settings.get('list');
        const response = await fetch(address, { signal: AbortSignal.timeout(30000) });
        const data = (await response.text()).match(/var ytInitialData = (\{.*?\});<\/script>/s);
        const results = data && JSON.parse(data[1]).contents?.twoColumnWatchNextResults;
        const panel = results?.playlist?.playlist;
        title = title || panel?.title || '';
        return (panel?.contents || []).map(item => item.playlistPanelVideoRenderer)
            .filter(video => /^[\w-]{11}$/.test(video?.videoId || ''))
            .map(video => [video.videoId, video.shortBylineText?.runs?.[0]?.text || '']);
    };
    // Each part starts near the video it was asked for, so asking for the last one gives more.
    const readMix = async () => {
        let last = first;
        while (videos.size < wanted) {
            const before = videos.size;
            let part = await readPart(last).catch(() => []);
            if (part.length === 0) part = await readPart(last);  // YouTube sometimes leaves the list out.
            for (const [id, channel] of part) videos.set(id, channel);
            if (videos.size === before) return;
            last = part[part.length - 1][0];
        }
    };
    // Puts one video from each channel first, so that fewer have to be opened to find different artists.
    const varied = () => {
        const channels = new Set();
        const others = [];
        const firsts = [...videos].filter(([id, channel]) => {
            const isNew = !channels.has(channel);
            channels.add(channel);
            if (!isNew) others.push([id, channel]);
            return isNew;
        });
        return [...firsts, ...others];
    };
    const finish = () => {
        if (videos.size === 1) {
            host.postMessage('failed:YouTube didn\'t suggest any songs like this one.');
            return;
        }
        const found = (settings.has('to_me_my_music_varied') ? varied() : [...videos]).slice(0, wanted);
        host.postMessage('playlist:0:' + found.map(([id]) => id).join(',') + ':' + title);
    };
    readMix().catch(() => {}).then(finish);  // If a later part fails, the songs found so far are used.
})();
)JS";

} // namespace to_me_my_music::player
