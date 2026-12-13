// fake-spotread: mimics the output of ArgyllCMS spotread so that
// dcxmtr.dll / dc24mtr.dll can be tested without an instrument.
//   space/any other key -> one "reading" (values increase with each reading)
//   q, Q, ESC           -> question like spotread, second q -> exit; EOF -> exit
// Option -black: returns Y = 0 (for the zeroFix test)
#include <stdio.h>
#include <string.h>

static const char* prompt =
	"\nPlace instrument on spot to be measured,\n"
	"and hit [A-Z] to read white and setup FWA compensation (keyed to letter)\n"
	"[a-z] to read and make FWA compensated reading from keyed reference\n"
	"'r' to set reference, 's' to save spectrum,\n"
	"'h' to toggle high res., 'k' to do a calibration\n"
	"Hit ESC or Q to exit, any other key to take a reading: ";

int main(int argc, char** argv)
{
	bool black = false;
	for (int i = 1; i < argc; i++)
		if (strcmp(argv[i], "-black") == 0)
			black = true;

	setvbuf(stdout, NULL, _IONBF, 0);
	printf("Fake spotread (test stand-in)\n");
	printf("%s", prompt);

	int n = 0;
	for (;;) {
		int c = getchar();
		if (c == EOF)
			break;
		if (c == 'q' || c == 'Q' || c == 27) {
			// like spotread: ask again after the first q
			printf("\n\nSpot read stopped at user request!\nHit Esc or Q to give up, any other key to retry:");
			int c2 = getchar();
			if (c2 == EOF || c2 == 'q' || c2 == 'Q' || c2 == 27)
				break;
			printf("%s", prompt);
			continue;
		}
		n++;
		double y = black ? 0.0 : 100.0 + n * 0.001;
		printf("\n Result is XYZ: %f %f %f, D50 Lab: 100.000000 0.000000 0.000000\n",
			95.047 + n * 0.001, y, 108.883 + n * 0.001);
		printf("%s", prompt);
	}
	printf("\n");
	return 0;
}
