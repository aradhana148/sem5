#lang sicp
(define (foldl f v l)
  (if (null? l)
      v
      (foldl f (f v (car l)) (cdr l))))

(define (running-max lst)
  (define (last ll)
    (if (null? (cdr ll))
        (car ll)
        (last (cdr ll))))
  (define (f l1 val)
    (cond ((null? l1) (list val))
          ((> (last l1) val) (append l1 (list (last l1))))
          (else (append l1 (list val)))))
  (foldl f '() lst))

(running-max '(3 1 4 2 6))
(running-max '(1 2 3))
(running-max '())          
(running-max '(5 4 3 2))   
(running-max '(10))        
(running-max '(2 2 2 3 2))