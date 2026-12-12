// PC only: IShow's music streams, through the sound driver's stream functions (ISND_STREAM_FUNCS). At
// 0x10075890-0x10075c10 in the original, between IShow.cpp and ITexture.cpp. The name is the 3.76 engine's object's
// there (target/LS3D.dll), whose functions are these as an AC3 player (IShow::AC3Open, AC3Close, AC3Play, AC3Stop,
// AC3Pause, the callback AC3CallbackFn). The header's zero vector has its $E at the end (0x10075bf0).
#include "IGraph/IGraph.h"
#include "ISound/ISound.h"

// The IShow objects with a stream open, which the callback looks through (PS2's name)
// GLOBAL: LS3DF 0x101c5db8
// GLOBAL: LS3DF11 0x101c2eb8
C_list<IShow *> m_IShowList;

// The driver tells the end of a stream (ISND_STREAM_END). Not static: a static function comes out after its first
// caller, OpenStream, and the original's is before it. A switch: an if compiles to other code.
// FUNCTION: LS3DF 0x100758e0
// FUNCTION: LS3DF11 0x10072770
void __stdcall StreamCallback(int stream, int event)
{
    switch (event) {
    case ISND_STREAM_END:
        for (int i = m_IShowList.size(); i--;) {
            IShow *show = m_IShowList[i];
            if (stream == show->m_Stream)
                show->m_StreamDone = true;
        }
        break;
    }
}

// FUNCTION: LS3DF 0x10075920
// FUNCTION: LS3DF11 0x100727b0
LS3D_RESULT IShow::OpenStream(const char *name, int unused)
{
    CloseStream();
    if (FAILED(pISndDriver->GetStreams()->Init(0)))
        return I3DERR_UNSUPPORTED;
    m_StreamInit = true;
    if (FAILED(pISndDriver->GetStreams()->Open(0, &m_Stream, StreamCallback, name, 0)))
        return I3DERR_NOFILE;
    // Added once. The pointer and the count are set before the size is tested: assigned after it, they take other
    // registers.
    bool found = false;
    IShow **p = &m_IShowList[0];
    int i = m_IShowList.size();
    if (m_IShowList.size()) {
        while (i--) {
            if (*p == this) {
                found = true;
                break;
            }
            p++;
        }
    }
    if (!found)
        m_IShowList.push_back(this);
    return I3D_OK;
}

// FUNCTION: LS3DF 0x10075a20
// FUNCTION: LS3DF11 0x100728b0
void IShow::CloseStream()
{
    m_StreamPaused = false;
    m_StreamDone = false;
    m_IShowList.remove(this);
    if (m_Stream != -1) {
        StopStream();
        if (FAILED(pISndDriver->GetStreams()->CloseStream(m_Stream)))
            return;
        m_Stream = -1;
    }
    if (m_StreamInit) {
        if (SUCCEEDED(pISndDriver->GetStreams()->Close(0)))
            m_StreamInit = false;
    }
}

// FUNCTION: LS3DF 0x10075ad0
// FUNCTION: LS3DF11 0x10072960
LS3D_RESULT IShow::PlayStream(bool loop)
{
    if (m_StreamPaused) {
        m_StreamPaused = false;
        if (FAILED(pISndDriver->GetStreams()->Resume(m_Stream)))
            return I3DERR_GENERIC;
    } else if (FAILED(pISndDriver->GetStreams()->Play(m_Stream, loop)))
        return I3DERR_GENERIC;
    return I3D_OK;
}

// FUNCTION: LS3DF 0x10075b30
// FUNCTION: LS3DF11 0x100729c0
LS3D_RESULT IShow::StopStream()
{
    return FAILED(pISndDriver->GetStreams()->Stop(m_Stream)) ? I3DERR_GENERIC : I3D_OK;
}

// FUNCTION: LS3DF 0x10075b60
// FUNCTION: LS3DF11 0x100729f0
LS3D_RESULT IShow::PauseStream()
{
    if (FAILED(pISndDriver->GetStreams()->Pause(m_Stream)))
        return I3DERR_GENERIC;
    m_StreamPaused = true;
    return I3D_OK;
}

// FUNCTION: LS3DF 0x10075b90
// FUNCTION: LS3DF11 0x10072a20
LS3D_RESULT IShow::SetStreamVolume(int volume)
{
    return FAILED(pISndDriver->GetStreams()->SetVolume(m_Stream, 0, volume)) ? I3DERR_GENERIC : I3D_OK;
}

// FUNCTION: LS3DF 0x10075bc0
// FUNCTION: LS3DF11 0x10072a50
LS3D_RESULT IShow::SetStreamPan(int pan)
{
    return FAILED(pISndDriver->GetStreams()->SetPan(m_Stream, 0, pan)) ? I3DERR_GENERIC : I3D_OK;
}
