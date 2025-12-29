#ifndef __ITV_ARRAY_H__
#define __ITV_ARRAY_H__

#define INSERT_ELEM(p_ar, i_oldsize, i_pos, elem)									\
	do {																			\
		if(!i_oldsize) (p_ar) = NULL;												\
		(p_ar) = krealloc(p_ar, ((i_oldsize) + 1) * sizeof(*(p_ar)), GFP_KERNEL);	\
		if((i_oldsize) - (i_pos)) {													\
			memmove((p_ar) + (i_pos) + 1, (p_ar) + (i_pos),							\
					((i_oldsize) - (i_pos)) * sizeof(*(p_ar)));						\
		}																			\
		(p_ar)[i_pos] = elem;														\
		(i_oldsize)++;																\
	} while(0)

#endif	/* __ITV_ARRAY_H__ */
