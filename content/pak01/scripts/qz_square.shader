qz/plasmaSquare
{
	nopicmip
	cull disable
	{
		map gfx/colors/qz_square_plasma.tga
		blendfunc add
	}
}

qz/rocketSquareFlash
{
	nopicmip
	cull disable
	{
		map gfx/colors/qz_square_flash.tga
		blendfunc add
	}
}

qz/rocketSquareFlare
{
	nopicmip
	cull disable
	{
		map gfx/colors/qz_square_flare.tga
		blendfunc add
	}
}

qz/rocketSquareExplosion
{
	nopicmip
	cull disable
	{
		map gfx/colors/qz_square_boom.tga
		blendfunc add
		rgbGen wave inversesawtooth 0.1 0.9 0 1
	}
}
