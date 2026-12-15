#include "ft_nm.h"

/* nm sorts symbols by name by default with strcoll, so the order follows the
 * locale collation order, exactly like binutils nm (which sets LC_COLLATE).
 * We use a stable, O(n log n) merge sort so that:
 *   - equal names keep their original symbol-table order (deterministic),
 *   - -r simply flips the comparison,
 *   - -p skips sorting entirely (symbols stay in symbol-table order).
 * A stable sort is preferred over qsort(3), which is not guaranteed stable. */
static int	sym_cmp(const struct s_symbol *a, const struct s_symbol *b,
			bool reverse)
{
	int	diff;

	diff = strcoll(a->name, b->name);
	if (reverse)
		return -diff;
	return diff;
}

static void	merge(struct s_symbol *arr, struct s_symbol *tmp,
			size_t lo, size_t mid, size_t hi, bool rev)
{
	size_t	i = lo;
	size_t	j = mid;
	size_t	k = lo;

	while (i < mid && j < hi) {
		if (sym_cmp(&arr[i], &arr[j], rev) <= 0)
			tmp[k++] = arr[i++];
		else
			tmp[k++] = arr[j++];
	}
	while (i < mid)
		tmp[k++] = arr[i++];
	while (j < hi)
		tmp[k++] = arr[j++];
	while (lo < hi) {
		arr[lo] = tmp[lo];
		lo++;
	}
}

static void	msort(struct s_symbol *arr, struct s_symbol *tmp,
			size_t lo, size_t hi, bool rev)
{
	size_t	mid;

	if (hi - lo < 2)
		return ;
	mid = lo + (hi - lo) / 2;
	msort(arr, tmp, lo, mid, rev);
	msort(arr, tmp, mid, hi, rev);
	merge(arr, tmp, lo, mid, hi, rev);
}

void	sort_symbols(struct s_data *ctx)
{
	struct s_symbol	*tmp;

	if (FT_NM_EXTRACT_OPT(ctx->options, FT_NM_OPT_p) || ctx->sym_count < 2)
		return ;
	tmp = calloc(ctx->sym_count, sizeof(*tmp));
	if (!tmp) {
		LOG_SYS("calloc")
		return ;
	}
	msort(ctx->symbols, tmp, 0, ctx->sym_count,
		FT_NM_EXTRACT_OPT(ctx->options, FT_NM_OPT_r) != 0);
	free(tmp);
}
