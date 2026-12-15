#include "ft_nm.h"

/* Find the first SHT_SYMTAB section header. The section header table itself
 * is bounds-checked by the caller, so indexing shdr[1..e_shnum) is safe. */
static const Elf64_Shdr	*find_symtab64(const Elf64_Shdr *shdr, uint16_t n)
{
	uint16_t	i;

	i = 0;
	while (++i < n)
		if (shdr[i].sh_type == SHT_SYMTAB)
			return (shdr + i);
	return (NULL);
}

static bool	parse_elf64(struct s_map *map, struct s_data *ctx)
{
	const Elf64_Ehdr	*hdr = (const Elf64_Ehdr *)map->base;
	const Elf64_Shdr	*shdr;
	const Elf64_Shdr	*symtab;
	const Elf64_Shdr	*strtab_sh;
	const Elf64_Sym		*sym;
	size_t			i;

	if (!m_inbounds(map, 0, sizeof(Elf64_Ehdr)) || !hdr->e_shnum || !hdr->e_shoff
		|| !m_inbounds(map, hdr->e_shoff, (size_t)hdr->e_shnum * sizeof(*shdr))) {
		LOG_MSG("no/invalid section header table")
		return false;
	}
	shdr = (const Elf64_Shdr *)(map->base + hdr->e_shoff);
	symtab = find_symtab64(shdr, hdr->e_shnum);
	if (!symtab || symtab->sh_entsize == 0 || symtab->sh_link >= hdr->e_shnum) {
		LOG_MSG("no usable symbol table")
		return true;
	}
	strtab_sh = shdr + symtab->sh_link;
	if (!m_inbounds(map, symtab->sh_offset, symtab->sh_size)
		|| !m_inbounds(map, strtab_sh->sh_offset, strtab_sh->sh_size)) {
		LOG_MSG("symbol or string table out of bounds")
		return false;
	}
	ctx->sym_count = symtab->sh_size / symtab->sh_entsize;
	ctx->symbols = ft_calloc(ctx->sym_count + 1, sizeof(*ctx->symbols));
	if (!ctx->symbols) {
		LOG_SYS("ft_calloc")
		return false;
	}
	sym = (const Elf64_Sym *)(map->base + symtab->sh_offset);
	i = 0;
	while (i < ctx->sym_count) {
		parse_elf_symbols64((const char *)(map->base + strtab_sh->sh_offset),
			sym + i, ctx->symbols + i);
		i++;
	}
	return true;
}

static const Elf32_Shdr	*find_symtab32(const Elf32_Shdr *shdr, uint16_t n)
{
	uint16_t	i;

	i = 0;
	while (++i < n)
		if (shdr[i].sh_type == SHT_SYMTAB)
			return (shdr + i);
	return (NULL);
}

static bool	parse_elf32(struct s_map *map, struct s_data *ctx)
{
	const Elf32_Ehdr	*hdr = (const Elf32_Ehdr *)map->base;
	const Elf32_Shdr	*shdr;
	const Elf32_Shdr	*symtab;
	const Elf32_Shdr	*strtab_sh;
	const Elf32_Sym		*sym;
	size_t			i;

	if (!m_inbounds(map, 0, sizeof(Elf32_Ehdr)) || !hdr->e_shnum || !hdr->e_shoff
		|| !m_inbounds(map, hdr->e_shoff, (size_t)hdr->e_shnum * sizeof(*shdr))) {
		LOG_MSG("no/invalid section header table")
		return false;
	}
	shdr = (const Elf32_Shdr *)(map->base + hdr->e_shoff);
	symtab = find_symtab32(shdr, hdr->e_shnum);
	if (!symtab || symtab->sh_entsize == 0 || symtab->sh_link >= hdr->e_shnum) {
		LOG_MSG("no usable symbol table")
		return true;
	}
	strtab_sh = shdr + symtab->sh_link;
	if (!m_inbounds(map, symtab->sh_offset, symtab->sh_size)
		|| !m_inbounds(map, strtab_sh->sh_offset, strtab_sh->sh_size)) {
		LOG_MSG("symbol or string table out of bounds")
		return false;
	}
	ctx->sym_count = symtab->sh_size / symtab->sh_entsize;
	ctx->symbols = ft_calloc(ctx->sym_count + 1, sizeof(*ctx->symbols));
	if (!ctx->symbols) {
		LOG_SYS("ft_calloc")
		return false;
	}
	sym = (const Elf32_Sym *)(map->base + symtab->sh_offset);
	i = 0;
	while (i < ctx->sym_count) {
		parse_elf_symbols32((const char *)(map->base + strtab_sh->sh_offset),
			sym + i, ctx->symbols + i);
		i++;
	}
	return true;
}

bool	parse_elf(int fd, struct s_data *ctx)
{
	struct s_map		*map;
	const unsigned char	*elf_ident;
	bool			ret = true;

	if (!map_elf(&ctx->map, fd))
		return false;
	map = &ctx->map;

	if (!m_inbounds(map, 0, EI_NIDENT)) {
		LOG_MSG("File too small : %zu", map->size);
		unmap_elf(map);
		return false;
	}

	elf_ident = (const unsigned char *)map->base;
	if (memcmp(elf_ident, ELFMAG, SELFMAG)) {
		LOG_MSG("Not a ELF file")
		unmap_elf(map);
		return false;
	}

	switch (elf_ident[EI_CLASS]) {
	case (ELFCLASS64):
		ret = parse_elf64(map, ctx);
		break;
	case (ELFCLASS32):
		ret = parse_elf32(map, ctx);
		break;
	default:
		ret = false;
		LOG_MSG("Unknown Architecture : %x", elf_ident[EI_CLASS])
	}
	return ret;
}
