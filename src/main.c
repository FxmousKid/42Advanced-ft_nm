#include "ft_nm.h"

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
		ft_printf("\n%s:\n", ctx->target_file);
	if (!parse_elf(fd, ctx)) {
		dprintf(2, "%s: %s: file format not recognized\n", PROG_NAME,
			ctx->target_file);
		close(fd);
		free_and_clear_data(ctx);
		return false;
	}
	display_symbols(ctx);
	close(fd);
	return free_and_clear_data(ctx);
}

int	main(int argc, char *argv[])
{
	struct s_data	ctx = {0};
	char		*default_target_files[] = {DEFAULT_TARGET_FILE, NULL};
	bool		ret = true;

	parse_cli(&ctx, &argc, argv);
	if (!*ctx.target_files)
		ctx.target_files = default_target_files;
	while (*ctx.target_files) {
		ft_strlcpy(ctx.target_file, *ctx.target_files, sizeof(ctx.target_file));
		if (!ft_nm(&ctx))
			ret = false;
		ctx.target_files++;
	}
	return (ret ? EXIT_SUCCESS : EXIT_FAILURE);
}
