#lang sicp

(define (flatten lst)
  (cond ((null? lst) '())
        ((not (pair? lst)) (list lst))
        (else (append (flatten (car lst)) (flatten (cdr lst))))))

(flatten '((1 2) (3 (4 5))))
(flatten '((a (b)) c))
(flatten '(()))
(flatten '(1 (2 (3 (4)))))
(flatten '((((x))))) 