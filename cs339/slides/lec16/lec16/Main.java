public class Main {
    public static void main(String[] args) {
        Person p1 = new Professor("Albus", "Dumbledore");

        ArrogantProf p2 = new ArrogantProf("Severus", "Sn");
        Professor p3=new Professor("A","B");

        Student s = new Student("Hermione", "Granger", 101);

        Course c = new Course(420, p2);
        c.addStudent(s);
        p3.say("hi");
        System.out.println(p3.whoAreYou());
        System.out.println(p2.whoAreYou());
        c.start();
    }
}

