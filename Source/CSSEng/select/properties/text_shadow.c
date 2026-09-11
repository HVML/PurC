#include <stdlib.h>
#include <string.h>
#include "bytecode/bytecode.h"
#include "bytecode/opcodes.h"
#include "select/propset.h"
#include "select/propget.h"
#include "select/properties/properties.h"
#include "select/properties/helpers.h"

css_error css__cascade_text_shadow(uint32_t opv,css_style *style,css_select_state *state)
{
 uint8_t type=CSS_TEXT_SHADOW_INHERIT;css_computed_text_shadow_list *list=NULL;uint16_t value=getValue(opv);
 if(!isInherit(opv)){if(value==TEXT_SHADOW_NONE)type=CSS_TEXT_SHADOW_NONE;else{uint32_t count=*((uint32_t*)style->bytecode);advance_bytecode(style,sizeof(uint32_t));list=calloc(1,sizeof(*list)+count*sizeof(list->items[0]));if(!list)return CSS_NOMEM;list->count=count;
  for(uint32_t i=0;i<count;i++){css_computed_text_shadow_item *it=&list->items[i];it->type=(uint8_t)*((uint32_t*)style->bytecode);advance_bytecode(style,sizeof(uint32_t));it->offset_x=*((css_fixed*)style->bytecode);advance_bytecode(style,sizeof(css_fixed));uint32_t u=*((uint32_t*)style->bytecode);advance_bytecode(style,sizeof(uint32_t));it->offset_x_unit=css__to_css_unit(u);it->offset_y=*((css_fixed*)style->bytecode);advance_bytecode(style,sizeof(css_fixed));u=*((uint32_t*)style->bytecode);advance_bytecode(style,sizeof(uint32_t));it->offset_y_unit=css__to_css_unit(u);it->blur=*((css_fixed*)style->bytecode);advance_bytecode(style,sizeof(css_fixed));u=*((uint32_t*)style->bytecode);advance_bytecode(style,sizeof(uint32_t));it->blur_unit=css__to_css_unit(u);it->color=*((css_color*)style->bytecode);advance_bytecode(style,sizeof(css_color));
   if(it->offset_x_unit==CSS_UNIT_CALC)it->offset_x=(css_fixed)css__cascade_transfer_calc(style,state,opv,it->offset_x);if(it->offset_y_unit==CSS_UNIT_CALC)it->offset_y=(css_fixed)css__cascade_transfer_calc(style,state,opv,it->offset_y);if(it->blur_unit==CSS_UNIT_CALC)it->blur=(css_fixed)css__cascade_transfer_calc(style,state,opv,it->blur);
  } type=count?list->items[0].type:CSS_TEXT_SHADOW_NONE;}}
 if(css__outranks_existing(getOpcode(opv),isImportant(opv),state,isInherit(opv)))return set_text_shadow(state->computed,type,list);free(list);return CSS_OK;
}

css_error css__set_text_shadow_from_hint(const css_hint *hint,css_computed_style *style){(void)hint;return set_text_shadow(style,CSS_TEXT_SHADOW_NONE,NULL);}
css_error css__initial_text_shadow(css_select_state *state){return set_text_shadow(state->computed,CSS_TEXT_SHADOW_NONE,NULL);}
static css_error copy_calc(const css_computed_style *src,css_computed_style *dst,css_fixed *value)
{
 uint32_t old=(uint32_t)*value;if(old>=src->calc_expression_count||!src->calc_expressions[old])return CSS_INVALID;css_calc_node *copy=css__calc_deep_copy(src->calc_expressions[old]);if(!copy)return CSS_NOMEM;uint32_t idx=dst->calc_expression_count;css_calc_node **arr=realloc(dst->calc_expressions,(idx+1)*sizeof(*arr));if(!arr){css__calc_destroy(copy);return CSS_NOMEM;}dst->calc_expressions=arr;arr[idx]=copy;dst->calc_expression_count++;*value=(css_fixed)idx;return CSS_OK;
}
css_error css__compose_text_shadow(const css_computed_style *parent,const css_computed_style *child,css_computed_style *result)
{
 uint8_t type=get_text_shadow(child);const css_computed_style *src=child;if(type==CSS_TEXT_SHADOW_INHERIT){src=parent;type=get_text_shadow(parent);}if(!src||!src->text_shadows)return set_text_shadow(result,type,NULL);size_t n=sizeof(*src->text_shadows)+src->text_shadows->count*sizeof(src->text_shadows->items[0]);css_computed_text_shadow_list *copy=malloc(n);if(!copy)return CSS_NOMEM;memcpy(copy,src->text_shadows,n);for(uint32_t i=0;i<copy->count;i++){css_computed_text_shadow_item *it=&copy->items[i];css_error e;if(it->offset_x_unit==CSS_UNIT_CALC&&(e=copy_calc(src,result,&it->offset_x))!=CSS_OK){free(copy);return e;}if(it->offset_y_unit==CSS_UNIT_CALC&&(e=copy_calc(src,result,&it->offset_y))!=CSS_OK){free(copy);return e;}if(it->blur_unit==CSS_UNIT_CALC&&(e=copy_calc(src,result,&it->blur))!=CSS_OK){free(copy);return e;}}return set_text_shadow(result,type,copy);
}
