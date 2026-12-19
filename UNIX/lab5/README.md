# Запуск
make  
sudo insmod lab5.ko  
ls -l /dev/lab  
Должно быть brw-rw - блочное устройство  
sudo dd if=/dev/lab of=/dev/null bs=4k count=100  
Чтение разрешено  
sudo dd if=/dev/lab bs=4096 count=1 2>/dev/null | od -An -tx1 -v | head -3  
Вернет только нули  
sudo dd if=/dev/zero of=/dev/lab bs=4k count=1  
Операция не позволена - запись запрещена, только чтение  
sudo rmmod lab5
