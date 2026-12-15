#include "ft_nm.h"

void	parse_elf_symbols64(const char *strtab,
			    const Elf64_Sym *sym_elf,
			    struct s_symbol *sym)
{
	sym->shndx = sym_elf->st_shndx;
	sym->name = strtab + sym_elf->st_name;
	sym->value = sym_elf->st_value;
	sym->info = sym_elf->st_info;
	sym->is_64_bit = true;
}

/* 32-bit twin of parse_elf_symbols64. The s_symbol fields are wide enough
 * to hold 32-bit values (value is Elf64_Addr, info is a single byte in both
 * formats), so we only flip is_64_bit so display/classify picks the right
 * address width and the right ELFxx_ST_* helpers. */
void	parse_elf_symbols32(const char *strtab,
			    const Elf32_Sym *sym_elf,
			    struct s_symbol *sym)
{
	sym->shndx = sym_elf->st_shndx;
	sym->name = strtab + sym_elf->st_name;
	sym->value = sym_elf->st_value;
	sym->info = sym_elf->st_info;
	sym->is_64_bit = false;
}
