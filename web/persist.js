// Web build: keeps EarTrainer's saved files (settings.json, history.db) in the
// browser's IndexedDB, so they survive reloads. Passed to the linker with
// --pre-js (see CMakeLists.txt), so it runs inside the generated module.
//
// Emscripten's files live in memory. /persistent (Paths::WEB_PERSISTENT_DIR)
// is mounted as IDBFS: it is filled from IndexedDB before main() runs, and
// written back every few seconds and when the page is hidden or closed.

Module['preRun'] = Module['preRun'] || [];
Module['preRun'].push(function () {
  FS.mkdir('/persistent');
  FS.mount(IDBFS, {}, '/persistent');

  // Hold main() back until the saved files are loaded.
  addRunDependency('eartrainer-load-saved-data');
  FS.syncfs(true, function (err) {
    if (err)
      console.error('EarTrainer: could not load saved data:', err);
    removeRunDependency('eartrainer-load-saved-data');
  });
});

Module['postRun'] = Module['postRun'] || [];
Module['postRun'].push(function () {
  var syncing = false;
  var again = false;

  // Writes what changed in /persistent to IndexedDB. One sync at a time; a
  // request during a sync runs another one after it.
  function save() {
    if (syncing) {
      again = true;
      return;
    }
    syncing = true;
    FS.syncfs(false, function (err) {
      syncing = false;
      if (err)
        console.error('EarTrainer: could not save data:', err);
      if (again) {
        again = false;
        save();
      }
    });
  }

  setInterval(save, 2000);
  document.addEventListener('visibilitychange', function () {
    if (document.visibilityState === 'hidden')
      save();
  });
  window.addEventListener('pagehide', save);
});
