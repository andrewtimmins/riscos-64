/*
 * Copyright 2026 RISC OS Developments Ltd
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/* ft/ftsystem.c: FreeType's system interface (memory, streams) for
 * NetPrinters: malloc and free; fonts only from memory. */

#include <ft2build.h>
#include FT_CONFIG_CONFIG_H
#include <freetype/internal/ftdebug.h>
#include <freetype/internal/ftstream.h>
#include <freetype/ftsystem.h>
#include <freetype/fterrors.h>
#include <freetype/fttypes.h>

static void *ft_alloc(FT_Memory memory, long size)
{
  (void)memory;
  return ft_smalloc((size_t)size);
}

static void *ft_realloc(FT_Memory memory, long cur_size, long new_size, void *block)
{
  (void)memory;
  (void)cur_size;
  return ft_srealloc(block, (size_t)new_size);
}

static void ft_free(FT_Memory memory, void *block)
{
  (void)memory;
  ft_sfree(block);
}

FT_BASE_DEF(FT_Error) FT_Stream_Open(FT_Stream stream, const char *filepathname)
{
  (void)stream;
  (void)filepathname;
  return FT_THROW(Cannot_Open_Resource);
}

FT_BASE_DEF(FT_Memory) FT_New_Memory(void)
{
  FT_Memory memory = (FT_Memory)ft_smalloc(sizeof(*memory));

  if (memory) {
    memory->user = NULL;
    memory->alloc = ft_alloc;
    memory->realloc = ft_realloc;
    memory->free = ft_free;
  }
  return memory;
}

FT_BASE_DEF(void) FT_Done_Memory(FT_Memory memory)
{
  ft_sfree(memory);
}
