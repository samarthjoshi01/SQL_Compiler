SELECT students.name,marks.subject,marks.score
FROM students INNER JOIN marks ON students.id = marks.id
WHERE marks.score >= 80;
