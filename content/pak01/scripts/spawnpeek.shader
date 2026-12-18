
spawnpeek_ghost
{
	sort 8
	{
		map $whiteimage
		rgbGen entity
		alphaGen entity
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
	}
}

spawnpeek_heat
{
	polygonOffset
	{
		map $whiteimage
		rgbGen vertex
		alphaGen vertex
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
	}
}
