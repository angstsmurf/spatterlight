/* Stands in for unp64.c in a capture build of an interpreter (capture.sh):
 * the real unp64() is compiled under another name, and the one here writes
 * every program it is handed, with its switches, into $UNP64_CAPTURE_DIR
 * before passing it on. That is how the samples of the regression tests are
 * taken from the game images of the Scott and Taylor test suites and the
 * UnQuill corpus.
 *
 *   <hash>.prg   the program, as unp64() got it
 *   <hash>.sw    the switch string (no file when there are none)
 *   log.tsv      one line per call: hash, and the file the interpreter was
 *                started on
 *
 * The hash is FNV-1a over the switches and the program, so that the same
 * program with other switches is another sample. */

#define unp64 unp64_real
#include "../unp64.c"
#undef unp64

#include <fcntl.h>
#include <unistd.h>

#ifdef __APPLE__
#include <crt_externs.h>
#endif

static uint64_t fnv1a(uint64_t hash, const uint8_t *data, size_t length) {
	for (size_t i = 0; i < length; i++) {
		hash ^= data[i];
		hash *= 0x100000001b3ULL;
	}
	return hash;
}

static void writeFile(const char *path, const void *data, size_t length) {
	/* O_EXCL: the suites run their probes in parallel, and the first one to
	 * see a sample writes it. */
	int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0644);
	if (fd < 0)
		return;
	if (write(fd, data, length) != (ssize_t)length)
		perror(path);
	close(fd);
}

int unp64(const uint8_t *compressed, size_t length, uint8_t *destinationBuffer, size_t *finalLength, const char *settings) {
	const char *dir = getenv("UNP64_CAPTURE_DIR");
	if (dir != NULL) {
		const char *switches = settings ? settings : "";
		uint64_t hash = fnv1a(0xcbf29ce484222325ULL, (const uint8_t *)switches, strlen(switches) + 1);
		hash = fnv1a(hash, compressed, length);
		char name[17];
		snprintf(name, sizeof name, "%016llx", (unsigned long long)hash);

		char path[4096];
		snprintf(path, sizeof path, "%s/%s.prg", dir, name);
		writeFile(path, compressed, length);
		if (*switches != '\0') {
			snprintf(path, sizeof path, "%s/%s.sw", dir, name);
			writeFile(path, switches, strlen(switches));
		}

		const char *source = "?";
#ifdef __APPLE__
		int argc = *_NSGetArgc();
		if (argc > 1)
			source = (*_NSGetArgv())[argc - 1];
#endif
		const char *slash = strrchr(source, '/');
		if (slash != NULL)
			source = slash + 1;
		char line[4096];
		int lineLength = snprintf(line, sizeof line, "%s\t%s\n", name, source);
		if (lineLength >= (int)sizeof line)
			lineLength = (int)sizeof line - 1;
		snprintf(path, sizeof path, "%s/log.tsv", dir);
		int fd = open(path, O_WRONLY | O_CREAT | O_APPEND, 0644);
		if (fd >= 0) {
			if (write(fd, line, (size_t)lineLength) != (ssize_t)lineLength)
				perror("log.tsv");
			close(fd);
		}
	}
	return unp64_real(compressed, length, destinationBuffer, finalLength, settings);
}
