/* Included by each renderer after its shader script loader and hash helper. */

typedef struct {
	char* buffers[MAX_SHADER_FILES];
	int count;
	int numStandard;
} qlShaderBuffers_t;

static long LoadQLShaderBuffers(qlShaderBuffers_t* shaders, qboolean shaderx) {
	static const char* const extensions[] = {".shader", ".shaderx2", ".shaderx"};
	long size = 0;
	int i;

	shaders->count = 0;
	shaders->numStandard = 0;
	for (i = 0; i < (shaderx ? ARRAY_LEN(extensions) : 2); i++) {
		int count;
		char** files = ri.FS_ListQLShaders(extensions[i], &count);

		if (!files) {
			continue;
		}
		count = MIN(count, MAX_SHADER_FILES - shaders->count);
		size += LoadQLShaderLayer(files, count, shaders->buffers + shaders->count);
		shaders->count += count;
		if (i == 0) {
			shaders->numStandard = count;
		}
		ri.FS_FreeFileList(files);
	}
	return size + shaders->count;
}

static void AppendQLShaderBuffers(char* end, const qlShaderBuffers_t* shaders) {
	int i;

	s_qlShaderText = shaders->count ? ++end : NULL;
	s_qlShaderExtensions = NULL;
	if (!s_qlShaderText) {
		return;
	}

	// The preceding NUL keeps the original shader scan bounded to Q3A scripts.
	*end = '\0';
	for (i = 0; i < shaders->count; i++) {
		char* buffer = shaders->buffers[i];

		if (i == shaders->numStandard) {
			s_qlShaderExtensions = end;
		}
		if (buffer) {
			int length = COM_Compress(buffer);

			Com_Memcpy(end, buffer, length);
			end += length;
			*end++ = '\n';
			*end = '\0';
		}
	}
	for (i = shaders->count - 1; i >= 0; i--) {
		if (shaders->buffers[i]) {
			ri.FS_FreeFile(shaders->buffers[i]);
		}
	}
	if (!s_qlShaderExtensions) {
		s_qlShaderExtensions = end;
	}
}

static int QLShaderTextNames(int* sizes, qboolean fill) {
	char* start[] = {s_qlShaderExtensions, s_qlShaderText};
	int i, count = 0;

	for (i = 0; i < ARRAY_LEN(start); i++) {
		char* p = start[i];

		while (p && (i == 0 || p < s_qlShaderExtensions)) {
			const char* oldp = p;
			const char* token = COM_ParseExt(&p, qtrue);

			if (!*token || (i == 1 && p > s_qlShaderExtensions)) {
				break;
			}
			// Shader lookup takes the first match. Index QL before the base scripts.
			ShaderTextName(oldp, token, sizes, fill);
			count++;
			SkipBracedSection(&p, 0);
		}
	}
	return count;
}
