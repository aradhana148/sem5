#lang sicp
(define (length lst)
  (define x 0)
  (define (iter lst)
    (if (null? lst)
        x
        (begin (set! x (+ x 1))
               (iter (cdr lst)))))
  (iter lst))

(define a '(4 5 3))
(length a)

(display "hi")

(pair? (cdr '(1 2)))

(define (concat l1 l2)
  (if (null? l1)
      l2
      (cons (car l1) (concat (cdr l1) l2))))
(concat '(1 2) '(3))