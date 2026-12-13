"""Verify real executable and extended-memory param.sfo in packaged VPK."""
import sys, zipfile, struct, hashlib
with zipfile.ZipFile(sys.argv[1]) as z:
    assert z.testzip() is None
    s=z.read("sce_sys/param.sfo")
    assert s[:4]==b"\x00PSF"
    keys,data,count=struct.unpack_from("<III",s,8)
    fields={}
    for i in range(count):
        key,fmt,length,maxlen,offset=struct.unpack_from("<HHIII",s,20+i*16)
        end=s.index(b"\x00",keys+key)
        fields[s[keys+key:end].decode()]=s[data+offset:data+offset+length]
    assert struct.unpack("<I",fields["ATTRIBUTE2"])[0]==12,fields
    e=z.read("eboot.bin")
    assert e[:4]==b"SCE\x00" and len(e)>1024*1024,(len(e),e[:4])
    print("VPK_EXTENDED_MEMORY_PASS ATTRIBUTE2=12 EBOOT_BYTES",len(e))
with open(sys.argv[1],"rb") as f:
    print("VPK_SHA256",hashlib.file_digest(f,"sha256").hexdigest())
