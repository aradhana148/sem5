#lang sicp
(define (fact n)
  (let ((p 1)
        (c 1))
    (define (i)
      (if (> c n)                       
          p
          (begin (set! p (* c p))
                 (set! c (+ c 1))
                 (i))))
    (i)))
(fact 5)
