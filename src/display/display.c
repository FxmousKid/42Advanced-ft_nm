#include "ft_nm.h"

/* Map a *defined* symbol to its lowercase (local) nm type letter from the
 * section it lives in. Uppercasing for global binding is done by the caller.
 * This mirrors how GNU nm decodes a symbol: section flags/type first, then
 * the special pseudo-sections (ABS, COMMON). */
static char	section_letter(struct s_symbol *sym, Elf64_Word sh_type,
			Elf64_Word sh_flags)
{
	if (sym->shndx == SHN_ABS)
		return FT_NM_STT_FILE;
	if (sym->shndx == SHN_COMMON)
		return 'c';
	if (sh_type == SHT_NOBITS && (sh_flags & SHF_ALLOC) && (sh_flags & SHF_WRITE))
		return FT_NM_SYM_BSS_LOCAL;
	if ((sh_flags & SHF_ALLOC) && (sh_flags & SHF_EXECINSTR))
		return FT_NM_TEXT_SECTION_LOCAL;
	if ((sh_flags & SHF_ALLOC) && (sh_flags & SHF_WRITE))
		return FT_NM_SYM_DATA_LOCAL;
	if (sh_flags & SHF_ALLOC)
		return FT_NM_SYM_READ_ONLY_LOCAL;
	return 'n';
}

static char	get_symbol_type(struct s_data *ctx, struct s_symbol *sym)
{
	Elf64_Word	sh_type;
	Elf64_Word	sh_flags;
	unsigned char	bind;
	char		c;

	bind = ELF64_ST_BIND(sym->info);
	if (sym->shndx == SHN_UNDEF)
		return (bind == STB_WEAK) ? FT_NM_SYM_WEAK_LOCAL : FT_NM_SYM_UNDEF;
	if (bind == STB_WEAK)
		return FT_NM_SYM_WEAK_GLOBAL;
	if (sym->is_64_bit) {
		sh_type = get_elf64_sym_parent_sh_type(&ctx->map, sym);
		sh_flags = get_elf64_sym_parent_sh_flag(&ctx->map, sym);
	} else {
		sh_type = get_elf32_sym_parent_sh_type(&ctx->map, sym);
		sh_flags = get_elf32_sym_parent_sh_flag(&ctx->map, sym);
	}
	c = section_letter(sym, sh_type, sh_flags);
	/* COMMON is always reported uppercase; FILE/abs-local stays lowercase. */
	if (c == 'c')
		return 'C';
	/* A symbol in a (non-alloc) debugging section is an 'N', not an 'n'. For
	 * section symbols sym->name has already been set to the section name. */
	if (c == 'n' && ft_strncmp(sym->name, ".debug", 6) == 0)
		return 'N';
	/* Uppercase for a global binding. A source-file symbol ('a', STT_FILE) is
	 * always local and must stay lowercase; a *global* absolute symbol becomes
	 * 'A', which is why we gate on the type, not on the letter. */
	if (bind == STB_GLOBAL && ELF64_ST_TYPE(sym->info) != STT_FILE)
		return ft_toupper(c);
	return c;
}

static bool	can_display_symbol(struct s_data *ctx, struct s_symbol *sym)
{
	t_ft_nm_option	opt = ctx->options;
	unsigned char	stype = ELF64_ST_TYPE(sym->info);
	unsigned char	bind;

	/* The index-0 null entry (NOTYPE, undefined, no name) is never printed. */
	if (stype == STT_NOTYPE && sym->shndx == SHN_UNDEF && *sym->name == '\0')
		return false;
	/* -u : undefined symbols only. */
	if (FT_NM_EXTRACT_OPT(opt, FT_NM_OPT_u))
		return sym->shndx == SHN_UNDEF;
	/* Default view hides section symbols, the source-file symbols and any
	 * other unnamed entry; -a (debug-syms) shows them all. */
	if (!FT_NM_EXTRACT_OPT(opt, FT_NM_OPT_a))
		if (stype == STT_SECTION || stype == STT_FILE || *sym->name == '\0')
			return false;
	/* -g : external (global or weak) symbols only. */
	if (FT_NM_EXTRACT_OPT(opt, FT_NM_OPT_g)) {
		bind = ELF64_ST_BIND(sym->info);
		if (bind != STB_GLOBAL && bind != STB_WEAK)
			return false;
	}
	return true;
}

/* Format the address column into buf (nul-terminated). Undefined symbols get
 * a blank column; defined symbols get lowercase, zero-padded hex, 16 wide for
 * 64-bit and 8 wide for 32-bit — exactly like GNU nm.
 *
 * We intentionally do our own hex formatting and emit every line through
 * ft_printf (which writes straight to fd 1). Mixing printf (buffered stdio)
 * with ft_printf (unbuffered write) reorders the output when stdout is not a
 * TTY: stdio holds the values back and flushes them all at program exit. */
static void	format_value(char *buf, struct s_symbol *sym)
{
	const char	*hex = "0123456789abcdef";
	int		width = sym->is_64_bit ? 16 : 8;
	uint64_t	v = (uint64_t)sym->value;
	int		i = width;

	if (sym->shndx == SHN_UNDEF) {
		while (i-- > 0)
			buf[i] = ' ';
		buf[width] = '\0';
		return ;
	}
	if (!sym->is_64_bit)
		v &= 0xffffffffUL;
	buf[width] = '\0';
	while (i-- > 0) {
		buf[i] = hex[v & 0xf];
		v >>= 4;
	}
}

/* A section symbol (STT_SECTION) has an empty st_name; nm displays it as the
 * name of the section it points to. Resolve that from the section-header
 * string table, with every offset bounds-checked so a crafted file can't walk
 * us off the mapping. Returns "" when it can't be resolved safely. */
static const char	*section_name(struct s_data *ctx, struct s_symbol *sym)
{
	struct s_map	*map = &ctx->map;
	size_t		off;

	if (sym->is_64_bit) {
		const Elf64_Ehdr	*h = (const Elf64_Ehdr *)map->base;

		if (sym->shndx >= h->e_shnum || h->e_shstrndx >= h->e_shnum)
			return "";
		off = get_elf64_strtbl_shdr(map)->sh_offset
			+ (get_elf64_shdr(map) + sym->shndx)->sh_name;
	} else {
		const Elf32_Ehdr	*h = (const Elf32_Ehdr *)map->base;

		if (sym->shndx >= h->e_shnum || h->e_shstrndx >= h->e_shnum)
			return "";
		off = get_elf32_strtbl_shdr(map)->sh_offset
			+ (get_elf32_shdr(map) + sym->shndx)->sh_name;
	}
	if (off >= map->size)
		return "";
	return (const char *)(map->base + off);
}

void	display_symbols(struct s_data *ctx)
{
	struct s_symbol	*sym;
	char		value[17];
	size_t		i;

	if (!ctx->symbols || ctx->sym_count == 0)
		return ;
	/* Give section symbols their section name BEFORE sorting, since nm orders
	 * them by that displayed name (and -a prints it). */
	i = 0;
	while (i < ctx->sym_count) {
		if (ELF64_ST_TYPE(ctx->symbols[i].info) == STT_SECTION)
			ctx->symbols[i].name = section_name(ctx, &ctx->symbols[i]);
		i++;
	}
	sort_symbols(ctx);
	i = 0;
	sym = ctx->symbols;
	while (i < ctx->sym_count) {
		if (can_display_symbol(ctx, sym)) {
			format_value(value, sym);
			ft_printf("%s %c %s\n", value, get_symbol_type(ctx, sym),
				sym->name);
		}
		sym++;
		i++;
	}
}
