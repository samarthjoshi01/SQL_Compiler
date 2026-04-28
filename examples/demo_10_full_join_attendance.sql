SELECT students.id,students.name,attendance.month,attendance.attendance_pct
FROM students FULL JOIN attendance ON students.id = attendance.id;
