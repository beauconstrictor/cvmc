syntax clear

setlocal iskeyword+=-
setlocal iskeyword+=.

syntax keyword jalec_loop
      \ while do-while forever range times stop

syntax keyword jalec_if
      \ if unless if-else try catch raise reraise ignore

syntax keyword jalec_keyword
      \ width size len
      \ var const enum extend struct type static
      \ region feature option custom
      \ import require include as
      \ get put load store at set unset
      \ do do8
      \ break abort assert
      \ exception exceptions.nameof
      \ drop-exception raised exception-was exception-name
      \ push-frame drop-frame push-local ref-local
      \ bind call icall

syntax keyword jalec_builtin
      \ neg abs sgn set-sgn
      \ add sub inc dec mul div-mod div mod udiv-mod udiv umod pow sqrt nroot
      \
      \ memset
      \
      \ bit.shl bit.shr bit.not bit.wise bit.and bit.nand bit.or
      \ bit.nor bit.xor
      \
      \ gt lt ge le eq ne bw ucmp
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
      \ time.ticks time.measure time.check
      \
      \ rand.seed rand.next rand.state rand.range rand.float
      \
      \ float.neg float.mul float.div float.add float.sub float.put
      \ float.repr float.from-int

syntax keyword jalec_type
      \ byte char bool i8 u8
      \ word int uint i16 u16 ptr func str exceptions locals size-t
      \ float time-t

syntax keyword jalec_enum
      \ exceptions.success exceptions.div-zero exceptions.root-neg
      \ exceptions.pow-neg exceptions.not-implemented
      \ exceptions.small-buf
      \
      \ exceptions.no-mem
      \
      \ exceptions.invalid-float
      \
      \ locals.sentinel locals.alloc locals.stop locals.timestamp

syntax keyword jalec_std_module
      \ float heap time rand bit str io is

syntax keyword jalec_constant
      \ float.pi float.e

highlight link jalec_loop Repeat
highlight link jalec_if Conditional
highlight link jalec_keyword Keyword
highlight link jalec_builtin Function

syntax match jalec_comment_oneline "--.*"
highlight link jalec_comment_oneline Comment
syntax region jalec_comment_multiline start=/</ end=/>/ contains=jalec_comment_multiline
highlight link jalec_comment_multiline Comment

syntax region jalec_str_literal start=/"/ skip=/\\"/ end=/"/ contains=jalec_str_escape
highlight link jalec_str_literal String

syntax match jalec_str_escape "\\." contained
highlight link jalec_str_escape SpecialChar

syntax match jalec_number "\<-\?\d\+\(\.\d\+\)\?\>"
highlight link jalec_number Number

syntax region jalec_char_literal start=+'+ skip=+\\.+ end=+'+ contains=jalec_str_escape
highlight link jalec_char_literal Character

syntax match jalec_definition /{:\zs[a-zA-Z0-9_.-]\+/
highlight link jalec_definition Define

syntax match jalec_internal /__[a-zA-Z0-9_-]*/
highlight link jalec_internal Error

highlight link jalec_enum Constant

highlight link jalec_constant Constant

syntax keyword jalec_bool true false
highlight link jalec_bool Boolean

syntax keyword jalec_nil nil
highlight link jalec_nil Constant

highlight link jalec_type Type

highlight link jalec_std_module Type
