#lang sicp
(define (kcadrs lst k)
  (cond ((= k 0) lst)
        ((null? lst) '())
        (else (kcadrs (cdr lst) (- k 1)))))
(define (skip lst k)
  (if (null? lst)
      '()
      (cons (car lst) (skip (kcadrs lst k) k))))
           
(define (interleave lst k)
  (define (helper lst k i)
    (if (> i k)
        '()
        (cons (skip lst k) (helper (cdr lst) k (+ i 1)))))
  (helper lst k 1))
  