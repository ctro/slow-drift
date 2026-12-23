// The FM-1 counts its power-ons to start somewhere new each time. A browser that has never been here starts the count anywhere.
globalThis.fm1App = {
  load(fm1) {
    const COUNT = 2;                                  // OBJ_COUNT in app.h; what this browser has kept is written over it
    new DataView(fm1.mem.buffer).setUint32(fm1.ex.web_store(COUNT), Math.random() * 2 ** 32, true);
    fm1.ex.web_store_set_len(COUNT, 4);
  },
};
