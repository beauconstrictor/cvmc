syntax clear

setlocal iskeyword+=-
setlocal iskeyword+=.

syntax keyword cvm_loop
      \ while do-while forever range times stop

syntax keyword cvm_if
      \ if unless if-else try catch raise reraise ignore

syntax keyword cvm_keyword
      \ width size len
      \ var const enum extend struct type static
      \ import require include as
      \ get put load store at set unset
      \ do doc
      \ break abort assert
      \ exception exceptions.nameof
      \ drop-exception raised exception-was exception-name
      \ push-frame drop-frame push-local ref-local
      \ bind call icall

syntax keyword cvm_builtin
      \ neg abs sgn set-sgn
      \ add sub inc dec mul div-mod div mod udiv-mod udiv umod pow sqrt nroot
      \
      \ memset
      \
      \ bit.shl bit.shr bit.not bit.wise bit.and bit.nand bit.or
      \ bit.nor bit.xor
      \
      \ gt lt ge le eq ne ucmp
      \ min max clamp
      \ norm not and nand or nor xor 
      \ dup drop swap over rot nip tuck
      \
      \ alloc
      \
      \ io.putc io.puti io.putu io.puts io.putl io.putb io.putf
      \ io.gets io.getc io.geti io.getf
      \
      \ str.len str.end str.cpy str.cmp
      \
      \ is.digit is.lower is.upper is.alpha is.alnum is.space
      \
      \ heap.alloc heap.free
      \
      \ time.ticks time.begin time.check
      \
      \ rand.seed rand.next rand.state
      \
      \ float.neg float.mul float.div float.add float.sub float.put
      \ float.repr float.from-int

syntax keyword cvm_type
      \ byte char bool i8 u8
      \ word int uint i16 u16 ptr func str exceptions locals size-t
      \ float

syntax keyword cvm_enum
      \ exceptions.success exceptions.div-zero exceptions.root-neg
      \ exceptions.pow-neg exceptions.not-implemented
      \ exceptions.small-buf
      \
      \ exceptions.no-mem
      \
      \ exceptions.invalid-float
      \
      \ locals.sentinel locals.alloc locals.stop

syntax keyword cvm_std_module
      \ float heap time rand bit str io is

syntax keyword cvm_constant
      \ float.pi float.e

highlight link cvm_loop Repeat
highlight link cvm_if Conditional
highlight link cvm_keyword Keyword
highlight link cvm_builtin Function

syntax match cvm_comment_oneline "--.*"
highlight link cvm_comment_oneline Comment
syntax region cvm_comment_multiline start=/</ end=/>/ contains=cvm_comment_multiline
highlight link cvm_comment_multiline Comment

syntax region cvm_str_literal start=/"/ skip=/\\"/ end=/"/ contains=cvm_str_escape
highlight link cvm_str_literal String

syntax match cvm_str_escape "\\." contained
highlight link cvm_str_escape SpecialChar

syntax match cvm_number "\<-\?\d\+\(\.\d\+\)\?\>"
highlight link cvm_number Number

syntax region cvm_char_literal start=+'+ skip=+\\.+ end=+'+ contains=cvm_str_escape
highlight link cvm_char_literal Character

syntax match cvm_definition /{:\zs[a-zA-Z0-9_.-]\+/
highlight link cvm_definition Define

syntax match cvm_internal /__[a-zA-Z0-9_-]*/
highlight link cvm_internal Error

highlight link cvm_enum Constant

highlight link cvm_constant Constant

syntax keyword cvm_bool true false
highlight link cvm_bool Boolean

syntax keyword cvm_nil nil
highlight link cvm_nil Constant

highlight link cvm_type Type

highlight link cvm_std_module Type
