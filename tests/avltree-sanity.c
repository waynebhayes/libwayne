// This software is part of github.com/waynebhayes/libwayne, and is Copyright(C) Wayne B. Hayes 2025, under the GNU LGPL 3.0
// (GNU Lesser General Public License, version 3, 2007), a copy of which is contained at the top of the repo.
#include "misc.h"
#include "avltree.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <assert.h>

int main(int argc, char *argv[])
{
	AVLTREE *tree = AvlTreeAlloc((pCmpFcn)strcmp, (pFointCopyFcn)strdup, (pFointFreeFcn)free, NULL, NULL);
	AvlTreeInsert(tree, (foint){.s="1"}, (foint){.s="one"});
	AvlTreeInsert(tree, (foint){.s="2"}, (foint){.s="two"});
	AvlTreeDelete(tree, (foint){.s="1"});
}
