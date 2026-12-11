/* Interface images can be registered directly, without a shader definition. */
static qboolean R_UseQLInterfaceImage(const char* name) {
	if (!Q_stricmpn(name, "ui/", 3) || !Q_stricmpn(name, "menu/", 5) ||
	    !Q_stricmpn(name, "fonts/", 6) || !Q_stricmpn(name, "gfx/2d/", 7) ||
	    !Q_stricmpn(name, "gfx/hud/", 8) || !Q_stricmpn(name, "icons/", 6)) {
		return ri.Cvar_VariableIntegerValue(Q3A_ASSETS_CVAR) != 0;
	}
	return qfalse;
}
