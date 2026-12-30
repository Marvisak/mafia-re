// Frame caches can read the reference count directly. In the dog's copy,
// this lets VC6 keep 1 for both the unwind state and the eviction check.
// The traffic takeover uses a separate EraseCachedItem wrapper so that
// vector::erase remains a call.
template<class T>
#ifdef GAME_CACHE_DIRECT_REF
LS3D_RESULT C_I3D_cache<T>::OpenFrame(T *obj, const char *name, uint flags, I3D_CACHE_CB_PROC *cb,
    void *context, void *reserved)
#elif defined(GAME_CACHE_DRIVER_SOUND)
LS3D_RESULT C_I3D_cache<T>::OpenDriverSound(T *obj, const char *name, uint flags, I3D_CACHE_CB_PROC *cb,
    void *context, void *reserved)
#elif defined(GAME_CACHE_WRECK)
LS3D_RESULT C_I3D_cache<T>::OpenWreck(T *obj, const char *name, uint flags, I3D_CACHE_CB_PROC *cb,
    void *context, void *reserved)
#elif defined(GAME_CACHE_TRAFFIC_MODEL)
LS3D_RESULT C_I3D_cache<T>::OpenTrafficModel(T *obj, const char *name, uint flags, I3D_CACHE_CB_PROC *cb,
    void *context, void *reserved)
#elif defined(GAME_CACHE_TRAFFIC_DRIVER)
LS3D_RESULT C_I3D_cache<T>::OpenTrafficDriver(T *obj, const char *name, uint flags, I3D_CACHE_CB_PROC *cb,
    void *context, void *reserved)
#elif defined(GAME_CACHE_ERASE_CALL)
LS3D_RESULT C_I3D_cache<T>::OpenForTakeover(T *obj, const char *name, uint flags, I3D_CACHE_CB_PROC *cb,
    void *context, void *reserved)
#elif defined(GAME_CACHE_HOLE)
LS3D_RESULT C_I3D_cache<T>::OpenHole(T *obj, const char *name, uint flags, I3D_CACHE_CB_PROC *cb,
    void *context, void *reserved)
#elif defined(GAME_CACHE_RACE_FALLBACK)
LS3D_RESULT C_I3D_cache<T>::OpenRaceFallback(T *obj, const char *name, uint flags, I3D_CACHE_CB_PROC *cb,
    void *context, void *reserved)
#else
LS3D_RESULT C_I3D_cache<T>::Open(T *obj, const char *name, uint flags, I3D_CACHE_CB_PROC *cb, void *context,
    void *reserved)
#endif
{
#if defined(GAME_CACHE_TRAFFIC_DRIVER) && defined(_MSC_VER) && _MSC_VER == 1200
    int i = S_traffic_entries::Size(items);
#else
    int i = items.size();
#endif
    while (i--) {
#ifdef GAME_CACHE_RACE_FALLBACK
        // Naming this entry keeps the destination model in EBX across the second lookup in C_opponent::GameInit.
        T *cached = items[i].obj;
        if (cached == obj)
#else
        if (items[i].obj == obj)
#endif
            break;
    }
    if (i != -1)
#ifdef GAME_CACHE_ERASE_CALL
        EraseCachedItem(i);
#else
        items.erase(items.begin() + i);
#endif
#if defined(GAME_WRECK_CACHE) && !defined(GAME_CACHE_WRECK)
    bool (C_str::*const matches)(const C_str &) const = &C_str::Match;
#endif
#ifdef GAME_CACHE_SHARE_INDEX
    uint j;
    for (j = 0; j < items.size(); j++) {
#else
    for (uint j = 0; j < items.size(); j++) {
#endif
#if defined(GAME_WRECK_CACHE) && !defined(GAME_CACHE_WRECK)
        const char *nm = name;
        if (!(items[j].name.*matches)(nm))
#elif defined(GAME_CACHE_WRECK) && defined(_MSC_VER) && _MSC_VER == 1200
        if (!S_entries::Read(items)[j].name.Match(name))
#elif defined(GAME_CACHE_DRIVER_SOUND)
        if (!items[j].name.Match(name))
#else
        const char *nm = name;
        if (!items[j].name.Match(nm))
#endif
            continue;
        Duplicate(obj, items[j].obj);
        return I3D_OK;
    }
    LS3D_RESULT ret = I3DERR_NOFILE;
    S_cache_cb_context c;
    c.cb = cb;
    c.context = context;
    uint fl = flags | I3DLOAD_BUILD_SECTORS;
    if (cb)
        fl |= I3DLOAD_ERRORS;
#ifdef GAME_CACHE_SHARE_INDEX
    for (j = 0; j < dirs.size(); j++) {
#else
    for (uint k = 0; k < dirs.size(); k++) {
#endif
#ifdef GAME_CACHE_DRIVER_SOUND
        // The driver's voice in C_human inlines the conversion of the path, even this far into the function.
        ret = obj->Open((dirs[k] + name).StrSite(), fl, LoadCallback, &c);
#elif defined(GAME_CACHE_WRECK)
        // The wreck's copy calls the string conversion before loading the model.
        ret = obj->Open(GetFileName(dirs[k] + name), fl, LoadCallback, &c);
#elif defined(GAME_CACHE_HOLE)
        // The fourth model lookup in C_game::Init stops inlining at dirs.begin() (0x5a31e1).
#pragma inline_depth(0)
        ret = obj->Open(dirs.begin()[j] + name, fl, LoadCallback, &c);
#elif defined(GAME_CACHE_SHARE_INDEX)
        ret = obj->Open(dirs[j] + name, fl, LoadCallback, &c);
#else
        ret = obj->Open(dirs[k] + name, fl, LoadCallback, &c);
#endif
        switch (ret) {
        case I3DERR_NOFILE:
            continue;
        case I3DERR_OUTOFMEM:
        case I3DERR_FILECORRUPTED:
            return ret;
        }
        if (ret < I3D_OK)
            continue;
        if (items.size() >= (uint)cache_size) {
            for (uint m = 0; m < items.size(); m++) {
#ifdef GAME_CACHE_HOLE
                if (items[m].obj->GetReferenceCount() == 1) {
#elif defined(GAME_CACHE_DIRECT_REF)
                if (items[m].obj->m_RefCount == 1) {
#else
                if (GetRefCount(items[m].obj) == 1) {
#endif
                    items[m].obj->Release();
#ifdef GAME_CACHE_HOLE
                    items.erase(&items[m]);
#else
                    items.erase(items.begin() + m);
#endif
                    break;
                }
            }
        }
        items.push_back(S_itm());
        items.back().name = name;
        T *copy = CreateNew();
        Duplicate(copy, obj);
        items.back().obj = copy;
#ifdef GAME_CACHE_HOLE
#pragma inline_depth()
#endif
        return ret;
    }
    if (cb)
        // STRING: GAME 0x632248
        cb(C_fstr("Failed to open file: %s", name), context);
    return ret;
}
