// Shared by Open and the traffic takeover's copy. VC6 inlines the
// latter's EraseCachedItem wrapper and keeps vector::erase as a call.
template<class T>
#ifdef GAME_CACHE_ERASE_CALL
LS3D_RESULT C_I3D_cache<T>::OpenForTakeover(T *obj, const char *name, uint flags, I3D_CACHE_CB_PROC *cb,
    void *context, void *reserved)
#else
LS3D_RESULT C_I3D_cache<T>::Open(T *obj, const char *name, uint flags, I3D_CACHE_CB_PROC *cb, void *context,
    void *reserved)
#endif
{
    int i = items.size();
    while (i--) {
        if (items[i].obj == obj)
            break;
    }
    if (i != -1)
#ifdef GAME_CACHE_ERASE_CALL
        EraseCachedItem(i);
#else
        items.erase(items.begin() + i);
#endif
    for (uint j = 0; j < items.size(); j++) {
        const char *nm = name;
        if (!items[j].name.Match(nm))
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
    for (uint k = 0; k < dirs.size(); k++) {
        ret = obj->Open(dirs[k] + name, fl, LoadCallback, &c);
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
                if (GetRefCount(items[m].obj) == 1) {
                    items[m].obj->Release();
                    items.erase(items.begin() + m);
                    break;
                }
            }
        }
        items.push_back(S_itm());
        items.back().name = name;
        T *copy = CreateNew();
        Duplicate(copy, obj);
        items.back().obj = copy;
        return ret;
    }
    if (cb)
        // STRING: GAME 0x632248
        cb(C_fstr("Failed to open file: %s", name), context);
    return ret;
}
