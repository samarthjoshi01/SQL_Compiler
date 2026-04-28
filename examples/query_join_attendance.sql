SELECT students.name,attendance.month,attendance.attendance_pct
FROM students
INNER JOIN attendance ON students.id = attendance.id
WHERE attendance.attendance_pct >= 90;
