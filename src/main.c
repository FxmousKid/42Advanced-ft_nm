#include "ft_nm.h"

/* Bounded copy into ctx->target_file (PATH_MAX + 1 wide; the CLI parser already
 * rejects longer names). Replaces libft's ft_strlcpy: copies at most size - 1
 * bytes and always nul-terminates, with no non-terminated truncation. */
static void	copy_target(char *dst, const char *src, size_t size)
{
	size_t	i;

	i = 0;
	if (size == 0)
		return ;
	while (src[i] && i < size - 1) {
		dst[i] = src[i];
		i++;
	}
	dst[i] = '\0';
}

/* The passed s_data is not created again everytime, it is
 * the same object passed in main loop for all target files.
 * So upon freeing data, we also have to clear it
 * e.g. ctx->alloc_ptr = NULL;
 * However we still need the target_files pointer (which is just argv)
 * to continue processing the next file. And the total files count
 * */
static bool	free_and_clear_data(struct s_data *ctx)
{
	char	**target_files = ctx->target_files;
	short	total_files = ctx->total_files;

	if (ctx->symbols)
		free(ctx->symbols);
	if (ctx->map.base && !unmap_elf(&ctx->map))
		return false;
	bzero(ctx, sizeof(*ctx));
	ctx->target_files = target_files;
	ctx->total_files = total_files;
	return true;
}

/* Process one file. Like nm, diagnostics go to stderr (never stdout, which is
 * reserved for the symbol list) and a failure here does not stop the remaining
 * files from being processed. The map/symbols are always released before we
 * return so the next file starts from a clean context. */
static bool	ft_nm(struct s_data *ctx)
{
	int	fd;

	fd = open(ctx->target_file, O_RDONLY);
	if (fd < 0) {
		LOG_SYS("open(%s, O_RDONLY)", ctx->target_file)
		dprintf(2, "%s: '%s': %s\n", PROG_NAME, ctx->target_file,
			strerror(errno));
		return false;
	}
	if (ctx->total_files > 1)
		dprintf(1, "\n%s:\n", ctx->target_file);
	if (!parse_elf(fd, ctx)) {
		dprintf(2, "%s: %s: file format not recognized\n", PROG_NAME,
			ctx->target_file);
		close(fd);
		free_and_clear_data(ctx);
		return false;
	}
	/* Like nm, report "no symbols" on stderr (exit stays 0) when the table has
	 * no real symbols: BFD/nm always skip entry 0, so an absent or empty symtab
	 * leaves sym_count at 0 (no symtab) or 1 (only the reserved null entry). */
	if (ctx->sym_count <= 1)
		dprintf(2, "%s: %s: no symbols\n", PROG_NAME, ctx->target_file);
	else
		display_symbols(ctx);
	close(fd);
	return free_and_clear_data(ctx);
}

int	main(int argc, char *argv[])
{
	struct s_data	ctx = {0};
	char		*default_target_files[] = {DEFAULT_TARGET_FILE, NULL};
	bool		ret = true;

	setlocale(LC_COLLATE, "");
	parse_cli(&ctx, &argc, argv);
	if (!*ctx.target_files)
		ctx.target_files = default_target_files;
	while (*ctx.target_files) {
		copy_target(ctx.target_file, *ctx.target_files, sizeof(ctx.target_file));
		if (!ft_nm(&ctx))
			ret = false;
		ctx.target_files++;
	}
	return (ret ? EXIT_SUCCESS : EXIT_FAILURE);
}
