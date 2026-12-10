/*aarch64.c - output AArch64 (GNU as) SWI veneers given a module defn
 *
 * Part of RiscOS-64's port of OSLib: a new back end for DefMod, beside
 * assembler.c's ARM32 ones.  Written for RiscOS-64 (2026) from DefMod's
 * own definitions (def.h) and Doc.Interface.ABI's description of a SWI on
 * AArch64; it reads no other OSLib text.
 *
 * It is part of DefMod, which is OSLib's tool, and so is under the same
 * licence as the rest of DefMod:
 *
 *    This programme is free software; you can redistribute it and/or modify
 *    it under the terms of the GNU General Public Licence as published by
 *    the Free Software Foundation; either version 1, or (at your option)
 *    any later version.
 *
 * What the veneers do.  A SWI on AArch64 is SVC #0 with the SWI number in
 * X10 and R0 to R9 in X0 to X9; it returns NZCV, V meaning that X0 points to
 * an error block (the X form of a SWI, number bit 17, is how a program
 * asks to be given the error).  A C function's arguments are in X0 to X7
 * and then on the stack, so every veneer
 *
 *    - keeps the pointers it must store results through (saves them in
 *      its frame, because the SWI changes X0 to X9),
 *    - moves the inputs to the registers the SWI wants, widening each as
 *      its type says: a value of 32 bits or fewer is zero-extended (the
 *      SWI reads W), an address or a pointer-sized type is passed whole,
 *    - loads any constants the definition gives,
 *    - issues the SWI,
 *    - for the X form, returns the error block if V is set; otherwise
 *      stores each output through its pointer (a null pointer is skipped,
 *      as OSLib's always were), a 32-bit output as 32 bits, a byte as a
 *      byte and an address as 64 bits, and returns 0,
 *    - for the plain form, returns the register (or the flags) the
 *      definition says is the value, after storing the other outputs.
 *
 * NZCV is returned as OSLib's flags word: N, Z, C and V are bits 31 to 28
 * as they are in the ARM32 CPSR, so _N, _Z, _C and _V are the same.
 *
 * The register X16 and X17 are the veneer's own (they are scratch under
 * the C calling convention); X17 keeps the flags the SWI returned.
 */

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "oslib/os.h"
#include "oslib/macros.h"

#include "x.h"
#include "lookup.h"

#include "aarch64.h"
#include "assembler.h"
#include "def.h"
#include "main.h"

osbool Aarch64 = FALSE;
lookup_t main_wide;

/*Names of types (as written in the SWI definition, "Module_Name") that are
  an address in a register but a 32-bit word in a block.  Loaded by -wide.*/
osbool aarch64_wide_name (const char *id)
{
   void *v = NULL;

   return main_wide != NULL && lookup (main_wide, id, &v) == NULL && v == (void *) 1;
}

/*A 64-bit integer type (a name given as Name:s or Name:u in the -wide file).*/
osbool aarch64_int64_name (const char *id)
{
   void *v = NULL;

   return main_wide != NULL && lookup (main_wide, id, &v) == NULL && v == (void *) 2;
}

os_error *aarch64_load_wide (const char *file)
{
   FILE *f = fopen (file, "r");
   char buffer [256], *colon;

   if (f == NULL)
   {
      fprintf (stderr, "Cannot open the -wide file %s\n", file);
      exit (1);
   }
   while (fscanf (f, "%255s", buffer) == 1)
      if (buffer [0] != '#')
      {
         void *kind = (void *) 1;

         if ((colon = strchr (buffer, ':')) != NULL)
         {
            *colon = '\0';
            kind = (void *) 2;
         }
         lookup_insert (main_wide, buffer, kind);
      }
   fclose (f);
   return NULL;
}

/*How wide a register holding something of type |t| is as a C value: 1, 2,
  4 or 8 bytes.*/
static int Width
(
   def_t    t,
   lookup_t types,
   int      depth
)
{
   def_t t1;

   if (depth > 8) return 4;

   switch (t->tag)
   {
      case def_TYPE_BYTE: case def_TYPE_CHAR:
         return 1;

      case def_TYPE_SHORT:
         return 2;

      case def_TYPE_REF: case def_TYPE_ASM:
      case def_TYPE_STRING: case def_TYPE_DATA:
         return 8;

      case def_TYPE_ID:
         if (aarch64_wide_name (t->data AS id) || aarch64_int64_name (t->data AS id))
            return 8;
         if (lookup (types, t->data AS id, (void **) &t1) == NULL)
         {
            if (t1 == NULL) return 4;      /*abstract, undefined here*/
            return Width (t1, types, depth + 1);
         }
         if (lookup (main_byte_wide, t->data AS id, NULL) == NULL)
            return 1;
         return 4;

      default:
         return 4;
   }
}

typedef struct
{
   int kind;      /*0 input, 1 output, 2 flags output*/
   int reg;       /*the SWI register (kinds 0 and 1)*/
   int width;     /*bytes the value occupies*/
} Param;

typedef struct
{
   int dst, src, width, off;   /*src < 0: from the stack at off*/
   osbool done;
} Move;

static void Ext (FILE *f, int dst, int src, int width)
{
   switch (width)
   {
      case 1: fprintf (f, "\tuxtb\tw%d, w%d\n", dst, src); break;
      case 2: fprintf (f, "\tuxth\tw%d, w%d\n", dst, src); break;
      case 8:
         if (dst != src) fprintf (f, "\tmov\tx%d, x%d\n", dst, src);
         break;
      default: fprintf (f, "\tmov\tw%d, w%d\n", dst, src); break;
   }
}

static void Load32 (FILE *f, int reg, unsigned v)
{
   fprintf (f, "\tmovz\tw%d, #0x%X\n", reg, v & 0xFFFFu);
   if (v >> 16 != 0)
      fprintf (f, "\tmovk\tw%d, #0x%X, lsl #16\n", reg, v >> 16);
}

static const char *Op (def_op op)
{
   switch (op)
   {
      case def_OP_DISJOINS:            return "orr";
      case def_OP_CONJOINS:            return "and";
      case def_OP_ADDS:                return "add";
      case def_OP_EXCLUSIVELY_DISJOINS: return "eor";
   }
   return "orr";
}

static int Set_Count (bits set)
{
   int n, c = 0;

   for (n = 0; n < 32; n++)
      if ((set & 1u << n) != 0)
         c++;
   return c;
}

static void Emit_Function
(
   FILE       *f,
   const char *swi,
   def_s       s,
   osbool      nonx,
   lookup_t    types
)
{
   char   c_name [def_ID_LIMIT + 1];
   Param  p [32];
   Move   mv [32];
   int    np = 0, nm, k, n, nsaved, frame, result, nout, blockreg, nblock, blockoff;
   bits   o, vreg;
   osbool need_flags, flags_value;
   unsigned swi_number;

   def_as_extern (c_name + (!nonx? 1: 0), swi);
   if (!nonx) c_name [0] = 'x';

   /*The same parameter order as the C header's declaration: inputs by
     register number, the outputs (the plain form leaves out the register
     it returns), and a pointer for the flags.*/
   result = s->value != NONE? def_bit_index (s->value, 0): -1;
   flags_value = nonx && result == def_FLAGS;
   o = s->o;
   vreg = 0;
   if (nonx && result >= 0 && result != def_FLAGS)
   {
      o &= ~(1u << result);
      vreg = 1u << result;
   }

   blockreg = -1;
   nblock = 0;
   if (def_using_block (s))
   {
      /*One input register points at a block that the C function builds
        from its arguments, one 32-bit word for each member (the block is
        on the stack; the SWI is given its address).*/
      for (n = 0; n < 10; n++)
         if ((s->i & 1u << n) != 0)
         {
            blockreg = n;
            nblock = s->inputs [n]->data AS list.count;
         }
      if (nblock > 8)
      {
         fprintf (stderr, "aarch64: %s: block of %d members\n", c_name, nblock);
         exit (1);
      }
      for (k = 0; k < nblock; k++)
      {
         def_t t = s->inputs [blockreg]->data AS list.members [k];
         p [np].kind = 3; p [np].reg = k;
         p [np].width = Width (t, types, 0);
         if (p [np].width == 8)
         {
            fprintf (stderr, "aarch64: %s: block member %d is an address\n",
                  c_name, k);
            exit (1);
         }
         np++;
      }
   }
   else
   for (n = 0; n < 10; n++)
      if ((s->i & 1u << n) != 0)
      {
         p [np].kind = 0; p [np].reg = n;
         if ((s->ri & 1u << n) != 0)
            p [np].width = 8;
         else
         {
            def_t t = s->inputs [n];
            p [np].width = Width (t, types, 0);
            if (t->tag == def_TYPE_STRUCT || t->tag == def_TYPE_UNION ||
                  t->tag == def_TYPE_ROW)
               fprintf (stderr, "aarch64: %s: input R%d is a %s by value\n",
                     c_name, n, "composite");
         }
         np++;
      }
   for (n = 0; n < 10; n++)
      if ((o & 1u << n) != 0)
      {
         p [np].kind = 1; p [np].reg = n;
         p [np].width = (s->ro & 1u << n) != 0? 8:
               Width (s->outputs [n], types, 0);
         np++;
      }
   if (s->f_out && !flags_value)
   {
      p [np].kind = 2; p [np].reg = 0; p [np].width = 4;
      np++;
   }

   /*Which parameters have to be kept across the SWI: the pointers to store
     through.  Those in registers are saved in the frame; those on the
     stack are read from where the caller put them.*/
   nsaved = 0;
   nout = 0;
   for (k = 0; k < np; k++)
      if (p [k].kind == 1 || p [k].kind == 2)
      {
         nout++;
         if (k < 8) nsaved++;
      }
   blockoff = 8 * nsaved;
   frame = (8 * nsaved + 4 * nblock + 15) / 16 * 16;

   fprintf (f, "\t.global\t%s\n\t.type\t%s, %%function\n\t.text\n\t.p2align 2\n"
         "%s:\n", c_name, c_name, c_name);
   if (frame > 0)
      fprintf (f, "\tsub\tsp, sp, #%d\n", frame);
   n = 0;
   for (k = 0; k < np && k < 8; k++)
      if (p [k].kind == 1 || p [k].kind == 2)
         fprintf (f, "\tstr\tx%d, [sp, #%d]\n", k, 8 * n++);

   for (k = 0; k < np; k++)
      if (p [k].kind == 3)
      {
         if (k < 8)
            fprintf (f, "\tstr\tw%d, [sp, #%d]\n", k, blockoff + 4 * p [k].reg);
         else
            fprintf (f, "\tldr\tw16, [sp, #%d]\n\tstr\tw16, [sp, #%d]\n",
                  frame + 8 * (k - 8), blockoff + 4 * p [k].reg);
      }

   /*Inputs to their registers: a parallel move, since a source may be
     another move's destination.*/
   nm = 0;
   for (k = 0; k < np; k++)
      if (p [k].kind == 0)
      {
         mv [nm].dst = p [k].reg;
         mv [nm].width = p [k].width;
         mv [nm].done = FALSE;
         if (k < 8) { mv [nm].src = k; mv [nm].off = 0; }
         else { mv [nm].src = -1; mv [nm].off = frame + 8 * (k - 8); }
         nm++;
      }
   while (TRUE)
   {
      int m, j, pending = 0, picked = -1;

      for (m = 0; m < nm; m++)
         if (!mv [m].done && mv [m].src >= 0) pending++;
      if (pending == 0) break;

      for (m = 0; m < nm && picked < 0; m++)
         if (!mv [m].done && mv [m].src >= 0)
         {
            osbool blocked = FALSE;
            for (j = 0; j < nm; j++)
               if (j != m && !mv [j].done && mv [j].src == mv [m].dst)
                  blocked = TRUE;
            if (!blocked) picked = m;
         }
      if (picked >= 0)
      {
         Ext (f, mv [picked].dst, mv [picked].src, mv [picked].width);
         mv [picked].done = TRUE;
      }
      else
      {
         /*A cycle: park one destination in X16 and read it from there.*/
         for (m = 0; m < nm; m++)
            if (!mv [m].done && mv [m].src >= 0) break;
         fprintf (f, "\tmov\tx16, x%d\n", mv [m].dst);
         for (j = 0; j < nm; j++)
            if (!mv [j].done && mv [j].src == mv [m].dst)
               mv [j].src = 16;
      }
   }
   for (n = 0; n < nm; n++)
      if (!mv [n].done && mv [n].src < 0)
         switch (mv [n].width)
         {
            case 1: fprintf (f, "\tldrb\tw%d, [sp, #%d]\n", mv [n].dst, mv [n].off); break;
            case 2: fprintf (f, "\tldrh\tw%d, [sp, #%d]\n", mv [n].dst, mv [n].off); break;
            case 8: fprintf (f, "\tldr\tx%d, [sp, #%d]\n", mv [n].dst, mv [n].off); break;
            default: fprintf (f, "\tldr\tw%d, [sp, #%d]\n", mv [n].dst, mv [n].off); break;
         }

   if (blockreg >= 0)
      fprintf (f, "\tadd\tx%d, sp, #%d\n", blockreg, blockoff);

   /*Constants.*/
   for (n = 0; n < 10; n++)
      if ((s->k & 1u << n) != 0)
      {
         if ((s->i & 1u << n) != 0)
         {
            Load32 (f, 16, (unsigned) s->constants [n]);
            fprintf (f, "\t%s\tw%d, w%d, w16\n", Op (s->op [n]), n, n);
         }
         else
            Load32 (f, n, (unsigned) s->constants [n]);
      }

   swi_number = (unsigned) s->swi | (!nonx? 1u << 17: 0);
   Load32 (f, 10, swi_number);
   fprintf (f, "\tsvc\t#0\n");

   need_flags = !nonx || s->f_out || flags_value;
   if (need_flags)
      fprintf (f, "\tmrs\tx17, nzcv\n");
   if (!nonx)
      fprintf (f, "\ttbnz\tx17, #28, 99f\n");

   /*Outputs.*/
   n = 0;
   for (k = 0; k < np; k++)
      if (p [k].kind == 1 || p [k].kind == 2)
      {
         if (k < 8) fprintf (f, "\tldr\tx16, [sp, #%d]\n", 8 * n++);
         else fprintf (f, "\tldr\tx16, [sp, #%d]\n", frame + 8 * (k - 8));
         fprintf (f, "\tcbz\tx16, 1f\n");
         if (p [k].kind == 2)
            fprintf (f, "\tstr\tw17, [x16]\n");
         else
            switch (p [k].width)
            {
               case 1: fprintf (f, "\tstrb\tw%d, [x16]\n", p [k].reg); break;
               case 2: fprintf (f, "\tstrh\tw%d, [x16]\n", p [k].reg); break;
               case 8: fprintf (f, "\tstr\tx%d, [x16]\n", p [k].reg); break;
               default: fprintf (f, "\tstr\tw%d, [x16]\n", p [k].reg); break;
            }
         fprintf (f, "1:\n");
      }

   if (!nonx)
      fprintf (f, "\tmov\tx0, #0\n99:\n");
   else if (flags_value)
      fprintf (f, "\tmov\tw0, w17\n");
   else if (vreg != 0 && result != 0)
      fprintf (f, "\tmov\tx0, x%d\n", result);

   if (frame > 0)
      fprintf (f, "\tadd\tsp, sp, #%d\n", frame);
   fprintf (f, "\tret\n\t.size\t%s, . - %s\n", c_name, c_name);
}

os_error *aarch64_output
(
   const char *title,
   const char *author,
   lookup_t    types,
   lookup_t    swis,
   const char *output,
   osbool      one_file
)
{
   char   *swi;
   def_s   s;
   void   *context = 0;
   FILE   *whole = NULL;
   char    name [FILENAME_MAX + 1], cmd [2 * FILENAME_MAX + 128];
   const char *as = getenv ("OSLIB_AS");

   if (as == NULL) as = "aarch64-elf-as";
   (void) one_file;

   if (output == NULL) return NULL;
   (void) whole;

   while (TRUE)
   {
      osbool nonx;
      os_error *error;

      if ((error = lookup_enumerate (swis, &swi, (void **) &s, &context)) != NULL)
         return error;
      if (context == 0) break;
      if (s->absent) continue;

      for (nonx = FALSE; nonx <= TRUE; nonx++)
      {
         char c_name [def_ID_LIMIT + 1];
         FILE *f;

         def_as_extern (c_name + (!nonx? 1: 0), swi);
         if (!nonx) c_name [0] = 'x';

         sprintf (name, "%s/%s.s", output, c_name);
         if ((f = fopen (name, "w")) == NULL)
         {
            fprintf (stderr, "Cannot write %s\n", name);
            exit (1);
         }
         fprintf (f, "/* %s: %s, %s.  Made by DefMod (aarch64 back end) from\n"
               " * the SWI definition.  OSLib is under the GNU General Public\n"
               " * Licence version 1 or later with the linking exception in\n"
               " * oslib_licence.c: this file is OSLib's output and carries\n"
               " * that licence (Doc.Licences.OldLibraries). */\n",
               c_name, title, author);
         Emit_Function (f, swi, s, nonx, types);
         fclose (f);

         sprintf (cmd, "%s -o %s/%s.o %s/%s.s", as, output, c_name, output,
               c_name);
         if (system (cmd) != 0)
         {
            fprintf (stderr, "assembler failed: %s\n", cmd);
            exit (1);
         }
         remove (name);
      }
   }
   return NULL;
}
