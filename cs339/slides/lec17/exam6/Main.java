import java.util.List;
import java.util.Arrays;

abstract class Shape{
    abstract double area();
    abstract double perimeter();
    public String toString(){
        if(this instanceof Circle){
            return "Circle with area = "+this.area()+" ,perimeter = "+this.perimeter();
        }
        else if(this instanceof Rectangle){
            return "Rectangle with area = "+this.area()+" ,perimeter = "+this.perimeter();
        }
        return "null";
    }
}

class Circle extends Shape{
    double r;
    Circle(double r){
        // super.s="Circle";
        this.r=r;
    }
    public double area(){
        return Math.PI*r*r;
    }
    public double perimeter(){
        return 2*Math.PI*r;
    }
}

class Rectangle extends Shape{
    double l;
    double b;
    Rectangle(double l,double b){
        // super.s="Rectangl";
        this.l=l;
        this.b=b;
    }
    public double area(){
        return l*b;
    }
    public double perimeter(){
        return 2*(l+b);
    }
}

class ShapeUtils{
    public static Shape largestShape(List<Shape> l){
        Shape out=l.get(0);
        double outa=0;
        for(Shape i:l){
            if(i.area()>outa){
                out=i;
                outa=i.area();
            }
        }
        return out;
    }
}

public class Main {
    public static void main(String[] args) {
        List<Shape> shapes = Arrays.asList(
            new Circle(1),
            new Rectangle(3, 5)
        );
        System.out.println(ShapeUtils.largestShape(shapes));
    }
}