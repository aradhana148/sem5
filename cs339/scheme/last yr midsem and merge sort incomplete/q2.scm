#lang sicp
(define (apply-n f n x)
  (define (ar f n x c r)
    (if (= c n)
        r
        (ar f n x (+ c 1) (f r))))
  (ar f n x 0 x))

(apply-n (lambda (y) (* y 2)) 3 1)
(apply-n (lambda (y) (+ y 1)) 5 0) 
(apply-n (lambda (y) (cons 'x y)) 3 '())
(apply-n (lambda (s) (string-append s "!")) 3 "hi")
(apply-n (lambda (y) (+ y 100)) 0 7) 