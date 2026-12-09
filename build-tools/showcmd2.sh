grep -o -- "-include [^ ]*" /tmp/cmd.txt | head -2
grep -o -- "-std=[^ ]*" /tmp/cmd.txt | tr "\n" " "
echo
