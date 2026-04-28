SELECT students.id,students.name,marks.subject,marks.score
FROM students LEFT JOIN marks ON students.id = marks.id;
