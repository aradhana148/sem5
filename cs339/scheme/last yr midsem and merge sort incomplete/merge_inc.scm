#lang sicp
(define (m l1 l2)
  (define l '())
  (define (last l)
    (cond ((null? l) 0)0
          ((null? (cdr l)) (car l))
          (else (last cdr l))))
  (define (addn l lst1 lst2)
    (let ((a (last l)))
      (cond 
            ((null? lst1) (append l lst2))
            ((null? lst2) (append l lst1))
            (else 
    
    