default:
	g++ main.cpp -o main

run: default
	./main

clean:
	rm -rf main
