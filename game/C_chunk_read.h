// Shared by Read and the forced inline copy used for the scene header in OpenBin.
        assert(!IsWrite());
        if (!IsOpen())
            return false;
        if (!IsWrite())
        {
            if (stack.size())
            {
                if (len > Max(0, stack.back() - GetPos()))
                    return false;
            }
            if ((int)dtaRead(handle, buffer, len) < len)
                return false;
            return true;
        }
        return false;
