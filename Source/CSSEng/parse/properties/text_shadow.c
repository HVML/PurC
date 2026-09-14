#include <stdbool.h>
#include "bytecode/bytecode.h"
#include "bytecode/opcodes.h"
#include "parse/properties/properties.h"
#include "parse/properties/utils.h"

#define MAX_TEXT_SHADOW_LAYERS 32
typedef struct { uint8_t type; css_fixed x,y,blur; uint32_t xu,yu,bu; css_color color; } tmp_shadow;

static css_error parse_layer(css_language *c,const parserutils_vector *v,int *ctx,css_style *result,tmp_shadow *out)
{
 css_fixed len[3]={0};uint32_t unit[3]={UNIT_PX,UNIT_PX,UNIT_PX};uint32_t n=0;bool color=false;uint16_t cv=0;uint32_t cc=0;
 while(true){consumeWhitespace(v,ctx);const css_token *t=parserutils_vector_peek(v,*ctx);if(!t||tokenIsChar(t,',')||css__parse_is_important_boundary(t))break;
  if(t->type==CSS_TOKEN_IDENT||t->type==CSS_TOKEN_HASH||t->type==CSS_TOKEN_FUNCTION){int cctx=*ctx;if(css__parse_colour_specifier(c,v,&cctx,&cv,&cc)==CSS_OK){if(color)return CSS_INVALID;color=true;*ctx=cctx;continue;}}
  if(n>=3)return CSS_INVALID;int lctx=*ctx;css_error e=css__parse_unit_specifier(c,v,&lctx,UNIT_PX,&len[n],&unit[n],result);if(e!=CSS_OK||unit[n]&(UNIT_ANGLE|UNIT_TIME|UNIT_FREQ|UNIT_PCT))return CSS_INVALID;if(n==2&&unit[n]!=UNIT_CALC&&len[n]<0)return CSS_INVALID;*ctx=lctx;n++;
 }
 if(n<2)return CSS_INVALID;out->type=CSS_TEXT_SHADOW_H|CSS_TEXT_SHADOW_V|(n>2?CSS_TEXT_SHADOW_BLUR:0)|(color?CSS_TEXT_SHADOW_COLOR:0);out->x=len[0];out->xu=unit[0];out->y=len[1];out->yu=unit[1];out->blur=n>2?len[2]:0;out->bu=n>2?unit[2]:UNIT_PX;out->color=color?cc:0;return CSS_OK;
}

css_error css__parse_text_shadow_impl(css_language *c,const parserutils_vector *v,int *ctx,css_style *result,int np)
{
 (void)np;int orig=*ctx;consumeWhitespace(v,ctx);const css_token *t=parserutils_vector_peek(v,*ctx);bool match=false;if(!t)return CSS_INVALID;
 if(t->type==CSS_TOKEN_IDENT&&lwc_string_caseless_isequal(t->idata,c->strings[INHERIT],&match)==lwc_error_ok&&match){parserutils_vector_iterate(v,ctx);return css_stylesheet_style_inherit(result,CSS_PROP_TEXT_SHADOW);}
 if(t->type==CSS_TOKEN_IDENT&&lwc_string_caseless_isequal(t->idata,c->strings[NONE],&match)==lwc_error_ok&&match){parserutils_vector_iterate(v,ctx);return css__stylesheet_style_appendOPV(result,CSS_PROP_TEXT_SHADOW,0,TEXT_SHADOW_NONE);}
 tmp_shadow items[MAX_TEXT_SHADOW_LAYERS];uint32_t count=0;css_error e;
 while(true){if(count==MAX_TEXT_SHADOW_LAYERS){*ctx=orig;return CSS_INVALID;}e=parse_layer(c,v,ctx,result,&items[count++]);if(e!=CSS_OK){*ctx=orig;return e;}consumeWhitespace(v,ctx);t=parserutils_vector_peek(v,*ctx);if(t&&tokenIsChar(t,',')){parserutils_vector_iterate(v,ctx);continue;}break;}
 e=css__stylesheet_style_appendOPV(result,CSS_PROP_TEXT_SHADOW,0,TEXT_SHADOW_SET|TEXT_SHADOW_LIST);if(e==CSS_OK)e=css__stylesheet_style_append(result,count);
 for(uint32_t i=0;e==CSS_OK&&i<count;i++){e=css__stylesheet_style_append(result,items[i].type);if(e==CSS_OK)e=css__stylesheet_style_vappend(result,6,items[i].x,items[i].xu,items[i].y,items[i].yu,items[i].blur,items[i].bu);if(e==CSS_OK)e=css__stylesheet_style_append(result,items[i].color);}
 if(e!=CSS_OK)*ctx=orig;return e;
}
