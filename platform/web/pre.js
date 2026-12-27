// Runs before main(). Files below /libsdl/<app> (SDL_GetPrefPath(NULL, app))
// are loaded from IndexedDB and written back after they change.
Module['lsafStatus'] = (message, button, action) => {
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
        reload.onclick = action || (() => location.reload());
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
        let pending = false, saving = false, failed = false, stopped = false;
        let waiters = [];

        // One writer. A request during a save needs a fresh pass because
        // IDBFS may already have enumerated the files for this transaction.
        function save() {
            if (saving || !pending) return;
            saving = true;
            pending = false;
            const batch = waiters;
            waiters = [];
            function finish(error) {
                saving = false;
                if (error) {
                    console.error('Storage sync failed', error);
                    failed = true;
                    Module['lsafStatus']('Changes are unsaved. Keep this tab open and check browser storage.',
                                         'Retry save', schedule);
                } else {
                    if (failed) document.getElementById('lsaf-status')?.remove();
                    failed = false;
                    if (stopped && !pending) Module['lsafStatus']('The application has closed.', 'Reload');
                }
                for (const resolve of batch) resolve(!error);
                if (pending) queueMicrotask(save);
            }
            try { FS.syncfs(false, finish); }
            catch (error) { finish(error); }
        }
        function schedule() {
            if (!pending) queueMicrotask(save);
            pending = true;
        }
        Module['lsafSync'] = () => new Promise(resolve => {
            waiters.push(resolve);
            schedule();
        });
        Module['lsafStopped'] = () => {
            stopped = true;
            schedule();
        };

        FS.mkdirTree(path);
        FS.mount(IDBFS, { autoPersist: true }, path);
        // Population itself creates files. Suppress automatic writes until
        // the initial read succeeds, including when it fails part-way.
        const originalQueue = IDBFS.queuePersist;
        let ready = false;
        IDBFS.queuePersist = mount => {
            if (mount.mountpoint !== path) return originalQueue(mount);
            if (ready) schedule();
        };
        function loaded(error) {
            if (error) {
                console.error('Storage load failed', error);
                Module['lsafStatus']('Could not load saved data. Application startup paused.', 'Retry');
                return;
            }
            ready = true;
            addEventListener('beforeunload', event => {
                if (pending || saving || failed) {
                    event.preventDefault();
                    event.returnValue = true;
                }
            });
            document.addEventListener('visibilitychange', () => {
                if (document.hidden && !stopped) schedule();
            });
            removeRunDependency('lsaf-storage');
        }
        try { FS.syncfs(true, loaded); }
        catch (error) { loaded(error); }
        navigator.storage?.persist?.();
        return new Promise(() => {}); // Hold the lock for the lifetime of the page.
    }).catch(error => {
        console.error(error);
        Module['lsafStatus']('Could not initialize browser storage.', 'Retry');
    });
});
