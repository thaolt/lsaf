// Runs before main(). Files below /libsdl/<app> (SDL_GetPrefPath(NULL, app))
// are loaded from IndexedDB and written back after they change.
Module['lsafStatus'] = (message, button) => {
    let box = document.getElementById('lsaf-status');
    if (!box) {
        box = document.body.appendChild(document.createElement('div'));
        box.id = 'lsaf-status';
        box.style.cssText = 'position:fixed;left:0;right:0;bottom:0;padding:16px;background:#fff3cd;' +
            'color:#3d2f00;font:16px sans-serif;text-align:center;z-index:10';
    }
    box.textContent = message + ' ';
    if (button) {
        const reload = box.appendChild(document.createElement('button'));
        reload.textContent = button;
        reload.onclick = () => location.reload();
    }
};

Module['preRun'] = [].concat(Module['preRun'] || [], () => {
    const name = Module['lsafStorage'];
    const path = '/libsdl/' + name;
    addRunDependency('lsaf-storage');

    // Two tabs would each hold a copy of the files and overwrite one another.
    if (!navigator.locks) {
        Module['lsafStatus']('Open this application over HTTPS or from localhost.');
        return;
    }
    navigator.locks.request('lsaf:' + name, { ifAvailable: true }, lock => {
        if (!lock) {
            Module['lsafStatus']('The application is already open in another tab.', 'Retry');
            return;
        }
        const syncfs = IDBFS.syncfs;
        const report = (error, done) => {
            if (error) {
                console.error('Storage sync failed', error);
                Module['lsafStatus']('Changes could not be saved. Free browser storage and reload.', 'Reload');
            }
            done(error);
        };
        // Retry once: a file can be deleted while a sync is reading the list.
        IDBFS.syncfs = (mount, populate, done) => syncfs(mount, populate, first => {
            if (!first) done(null);
            else syncfs(mount, populate, error => report(error, done));
        });
        FS.mkdirTree(path);
        FS.mount(IDBFS, { autoPersist: true }, path);
        FS.syncfs(true, error => {
            if (!error) removeRunDependency('lsaf-storage');
        });
        navigator.storage?.persist?.();
        return new Promise(() => {}); // Hold the lock for the lifetime of the page.
    });

    let saving = false;
    IDBFS.onAutoPersistStateChanged = active => saving = active;
    addEventListener('beforeunload', event => {
        if (saving) event.preventDefault();
    });
    Module['lsafStopped'] = () => FS.syncfs(false, error => {
        if (!error) Module['lsafStatus']('The application has closed.', 'Reload');
    });
});
