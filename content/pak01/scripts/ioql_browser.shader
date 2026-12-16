// ui/ioql/ enables alpha-weighted UI mipmaps in all three renderers.
ui/ioql/browser/ql
{
    nopicmip
    {
        clampmap ui/ioql/browser/ql.png
        blendFunc blend
        rgbGen exactVertex
        alphaGen vertex
    }
}

ui/ioql/browser/q3a
{
    nopicmip
    {
        clampmap ui/ioql/browser/q3a.png
        blendFunc blend
        rgbGen exactVertex
        alphaGen vertex
    }
}
