SELECT students.id,students.name,attendance.month,attendance.attendance_pct
FROM students RIGHT JOIN attendance ON students.id = attendance.id;
