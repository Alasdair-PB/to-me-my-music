#include "page_script.h"

namespace to_me_my_music::player {

const wchar_t page_script[] = LR"JS(
(() => {
    if (window !== window.top || location.hostname !== 'www.youtube.com' || !window.MediaSource) return;
    if (new URLSearchParams(location.search).has('to_me_my_music_mix')) return;
    const host = window.chrome.webview;
    const streams = new WeakMap();  // The sound loaded into each MediaSource
    const owners = new WeakMap();   // The sound that each audio SourceBuffer belongs to
    const sources = new Map();      // MediaSources by the address given to the player
    let active = null;              // The sound of the video itself, rather than of an advert
    let isAnnounced = false;
    let isDone = false;
    let lastActivity = '';
    let loaded = 0;
    let loadedAt = performance.now();
    let movedAt = 0;
    let wrongLengthSince = 0;
    let refusedSince = 0;
    let watchedPlayer = null;

    const fail = reason => {
        if (!isDone) host.postMessage('failed:' + reason);
        isDone = true;
    };
    const report = activity => {
        if (activity !== lastActivity) host.postMessage(activity);
        lastActivity = activity;
    };

    // Windows can read AAC sound but not always Opus, so the page is told that Opus isn't available.
    const isUnwanted = type => /^audio\/webm|opus/i.test(type || '');
    const isTypeSupported = MediaSource.isTypeSupported.bind(MediaSource);
    MediaSource.isTypeSupported = type => !isUnwanted(type) && isTypeSupported(type);
    if (navigator.mediaCapabilities) {
        const decodingInfo = navigator.mediaCapabilities.decodingInfo.bind(navigator.mediaCapabilities);
        navigator.mediaCapabilities.decodingInfo = async options =>
            options && options.audio && isUnwanted(options.audio.contentType)
                ? { supported: false, smooth: false, powerEfficient: false }
                : decodingInfo(options);
    }

    const toText = bytes => {
        const step = 8192;
        let text = '';
        for (let start = 0; start < bytes.length; start += step)
            text += String.fromCharCode(...bytes.subarray(start, start + step));
        return btoa(text);
    };
    const copyOf = data => ArrayBuffer.isView(data)
        ? new Uint8Array(data.buffer, data.byteOffset, data.byteLength).slice()
        : new Uint8Array(data).slice();
    // null marks a restart. Until it is known what a stream is, its parts wait here.
    const send = part => host.postMessage(part ? 'sound:' + toText(part) : 'restart');
    const take = (stream, part) => {
        if (isDone) return;
        if (stream === active) send(part); else stream.parts.push(part);
    };

    const createObjectURL = URL.createObjectURL.bind(URL);
    URL.createObjectURL = object => {
        const address = createObjectURL(object);
        if (object instanceof MediaSource) sources.set(address, object);
        return address;
    };
    const addSourceBuffer = MediaSource.prototype.addSourceBuffer;
    MediaSource.prototype.addSourceBuffer = function (type) {
        const buffer = addSourceBuffer.call(this, type);
        if (/^audio\//i.test(type)) {
            const stream = { type, parts: [] };
            streams.set(this, stream);
            owners.set(buffer, stream);
        }
        return buffer;
    };
    const appendBuffer = SourceBuffer.prototype.appendBuffer;
    SourceBuffer.prototype.appendBuffer = function (data) {
        const stream = owners.get(this);
        const part = stream ? copyOf(data) : null;
        appendBuffer.call(this, data);
        if (stream) take(stream, part);  // Only once the browser has accepted it
    };
    const abort = SourceBuffer.prototype.abort;
    SourceBuffer.prototype.abort = function () {
        const stream = owners.get(this);
        abort.call(this);
        if (stream) take(stream, null);
    };

    const player = () => document.querySelector('#movie_player');
    const isAdvert = () => player().classList.contains('ad-showing');
    // Whether YouTube is showing its Skip button. Only the user clicks it.
    const canSkip = () => [...player().querySelectorAll('button[class*="skip-ad"], button[class*="ad-skip"]')]
        .some(button => !button.disabled && button.getClientRects().length > 0);
    const details = () => {
        const response = player().getPlayerResponse ? player().getPlayerResponse() : null;
        return (response && response.videoDetails) || {};
    };
    // The names that YouTube shows below the description, such as the song's and the artist's
    const credits = () => {
        const found = [];
        const search = value => {
            if (!value || typeof value !== 'object') return;
            const credit = value.videoAttributeViewModel;
            if (credit) found.push(credit.title, credit.subtitle);
            else for (const inner of Object.values(value)) search(inner);
        };
        search((window.ytInitialData || {}).engagementPanels);
        return found;
    };
    const tidy = text => String(text || '').replace(/\s/g, ' ');  // Tabs and new lines separate what is sent.
    const describe = element => [element.duration, tidy(details().author), tidy(title()),
        (details().keywords || []).map(tidy).join('\t'), credits().map(tidy).join('\t')].join('\n');
    const title = () => details().title || document.title.replace(/ - YouTube$/, '');

    // YouTube says why when it won't play a video, such as one that is private or removed.
    const isPlayable = () => {
        const response = (player() && player().getPlayerResponse && player().getPlayerResponse())
            || window.ytInitialPlayerResponse;
        const answer = response && response.playabilityStatus;
        if (!answer || !answer.status || answer.status === 'OK') {
            refusedSince = 0;
            return true;
        }
        refusedSince = refusedSince || performance.now();
        if (performance.now() - refusedSince > 5000)
            fail('YouTube won\'t play this video' + (answer.reason ? ': ' + answer.reason : '.'));
        return false;
    };

    // The advert's length differs from the video's, which catches one that isn't marked as an advert.
    const hasRightLength = element => {
        const now = performance.now();
        const length = Number(details().lengthSeconds) || 0;
        if (length > 0 && Math.abs(element.duration - length) <= 2) {
            wrongLengthSince = 0;
            return true;
        }
        wrongLengthSince = wrongLengthSince || now;
        const waited = now - wrongLengthSince;
        if (length === 0) return waited > 5000;  // The page may not have given the length yet.
        if (waited > 20000) fail('YouTube has mixed adverts into this video, so its sound can\'t be separated.');
        return false;
    };
    const activate = (stream, element) => {
        if (!/^audio\/mp4/i.test(stream.type)) {
            fail('YouTube only offers this video\'s sound in a format To Me, My Music can\'t use.');
            return;
        }
        if (!isAnnounced) {
            host.postMessage('video:' + describe(element));
            useSmallPicture();  // Afterwards, because the length can be unknown while the picture changes
        }
        isAnnounced = true;
        active = stream;
        send(null);
        for (const part of stream.parts.splice(0)) send(part);
    };
    // The page only loads a certain amount ahead, so moving to the end of what has loaded makes it load more.
    // Each move waits for the last one to finish and for new sound, because moving again could cancel a request.
    const moveOn = element => {
        const now = performance.now();
        const sinceMove = now - movedAt;
        const hasNewSound = loadedAt > movedAt;
        if ((element.seeking && sinceMove < 2000) || (!hasNewSound && sinceMove < 4000)) return;
        const isBehind = loaded - element.currentTime > 3;
        const isPastGap = (element.ended || element.currentTime > loaded + 2) && now - loadedAt > 4000;
        if (!isBehind && !isPastGap) return;
        const target = Math.max(0, loaded - 1);
        if (player().seekTo) player().seekTo(target, true); else element.currentTime = target;
        movedAt = now;
    };
    // The picture isn't used, so less of it is loaded. Lower settings could also lower the sound quality.
    const useSmallPicture = () => {
        if (player().setPlaybackQualityRange) player().setPlaybackQualityRange('medium', 'medium');
    };
    // Reacts as soon as the page marks the start or end of an advert.
    const watchAdverts = () => {
        if (watchedPlayer === player()) return;
        watchedPlayer = player();
        new MutationObserver(update).observe(watchedPlayer, { attributes: true, attributeFilter: ['class'] });
    };
    const update = () => {
        if (isDone || !isPlayable()) return;
        const element = document.querySelector('#movie_player video');
        if (!element || !player()) return;
        element.muted = true;
        watchAdverts();
        if (isAdvert()) { wrongLengthSince = 0; report(canSkip() ? 'skippable-advert' : 'advert'); return; }
        report('loading');
        if (element.duration === Infinity) {
            fail('Live streams have no end, so they can\'t be converted.');
            return;
        }
        if (!(element.duration > 0) || !hasRightLength(element)) return;
        const stream = streams.get(sources.get(element.src));
        if (!stream) return;
        if (stream !== active) activate(stream, element);
        if (isDone) return;
        if (element.playbackRate !== 2) element.playbackRate = 2;
        if (element.paused && !element.ended) element.play().catch(() => {});
        moveOn(element);
    };
    host.addEventListener('message', event => {
        if (typeof event.data !== 'string' || !event.data.startsWith('loaded:')) return;
        const seconds = Number(event.data.slice(7));
        if (seconds > loaded) loadedAt = performance.now();
        loaded = seconds;
        update();
    });
    for (const type of ['loadedmetadata', 'durationchange', 'playing', 'seeked', 'ended'])
        document.addEventListener(type, update, true);
    setInterval(update, 1000);  // A backup, in case loading stalls and nothing happens to react to
})();
)JS";

} // namespace to_me_my_music::player
