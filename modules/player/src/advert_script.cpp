#include "advert_script.h"

namespace to_me_my_music::player {

const wchar_t advert_script[] = LR"JS(
(() => {
    if (window !== window.top || location.hostname !== 'www.youtube.com' || location.pathname !== '/watch') return;
    if (location.hash !== '#to_me_my_music_no_adverts') return;
    const host = window.chrome.webview;
    const advertFields = ['adPlacements', 'adSlots', 'playerAds', 'adBreakHeartbeatParams'];

    const clean = data => {
        if (!data || typeof data !== 'object') return data;
        for (const response of [data, data.playerResponse]) {
            if (!response || typeof response !== 'object') continue;
            for (const field of advertFields) delete response[field];
        }
        return data;
    };
    // The first video's details are written into the page. Later ones are fetched.
    let firstResponse;
    Object.defineProperty(window, 'ytInitialPlayerResponse', {
        get: () => firstResponse,
        set: response => { firstResponse = clean(response); },
    });
    const parse = JSON.parse;
    JSON.parse = function (...values) { return clean(parse.apply(this, values)); };
    const json = Response.prototype.json;
    Response.prototype.json = async function () { return clean(await json.call(this)); };

    const isShown = name => {
        const element = document.querySelector(name);
        return !!element && element.getClientRects().length > 0;
    };
    const stop = reason => {
        clearInterval(timer);
        if (reason) host.postMessage('failed:' + reason);
    };
    let waitingSince = performance.now();
    const timer = setInterval(() => {
        const video = document.querySelector('#movie_player video');
        const player = document.querySelector('#movie_player');
        if (isShown('ytd-enforcement-message-view-model')) stop('YouTube noticed that adverts were blocked');
        else if (player && player.classList.contains('ad-showing')) stop();  // The page script reports adverts.
        else if (isShown('ytd-consent-bump-v2-lightbox')) waitingSince = performance.now();  // Someone has to answer.
        else if (video && video.currentTime > 0) stop();
        else if (performance.now() - waitingSince > 25000) stop('YouTube didn\'t start the video');  // It can hold a video back for 10 seconds.
    }, 500);
})();
)JS";

} // namespace to_me_my_music::player
