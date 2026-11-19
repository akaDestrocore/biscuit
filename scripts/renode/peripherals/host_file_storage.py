import os

if 'gFile' not in globals():
    gFile = None
    gStatus = 0     # 0 OK, 1 ERROR, 2 EOF, 3 BUSY
    gLen = 0
    gPendingReadLen = 0
    gNameBuf = bytearray(64)
    gDataBuf = bytearray(512)
    gRootDir = os.environ.get('RENODE_HOST_STORAGE_ROOT', '/home/destro/WORKSPACE/VS_Code/STM32/GENX_400HF_L/tmp/host_storage')

CMD_OFFSET, STATUS_OFFSET, LEN_OFFSET = 0x00, 0x04, 0x08
NAME_OFFSET, NAME_LEN = 0x40, 64
DATA_OFFSET, DATA_LEN = 0x100, 512
CMD_OPEN, CMD_READ, CMD_CLOSE = 1, 2, 3
STATUS_OK, STATUS_ERROR, STATUS_EOF = 0, 1, 2

offset = request.Offset

if request.IsWrite:
    value = request.Value
    if offset == CMD_OFFSET:
        cmd = value & 0xFF
        if cmd == CMD_OPEN:
            name = bytes(gNameBuf).split(b'\x00', 1)[0].decode('ascii', 'replace')
            path = os.path.join(gRootDir, name.lstrip('/'))
            try:
                gFile = open(path, 'rb')
                gStatus = STATUS_OK
            except OSError:
                gFile = None
                gStatus = STATUS_ERROR
        elif cmd == CMD_READ:
            if gFile is None:
                gStatus = STATUS_ERROR
            else:
                chunk = gFile.read(min(gPendingReadLen, DATA_LEN))
                gDataBuf[:len(chunk)] = chunk
                gLen = len(chunk)
                gStatus = STATUS_EOF if len(chunk) == 0 else STATUS_OK
        elif cmd == CMD_CLOSE:
            if gFile is not None:
                gFile.close()
                gFile = None
            gStatus = STATUS_OK
    elif offset == LEN_OFFSET:
        gPendingReadLen = value
    elif NAME_OFFSET <= offset < NAME_OFFSET + NAME_LEN:
        gNameBuf[offset - NAME_OFFSET] = value & 0xFF
elif request.IsRead:
    if offset == STATUS_OFFSET:
        request.Value = gStatus
    elif offset == LEN_OFFSET:
        request.Value = gLen
    elif DATA_OFFSET <= offset < DATA_OFFSET + DATA_LEN:
        request.Value = gDataBuf[offset - DATA_OFFSET]
    else:
        request.Value = 0