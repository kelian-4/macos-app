#import <Foundation/Foundation.h>
int main(void) {
    puts("avant"); fflush(stdout);
    @try { [NSException raise:@"Essai" format:@"raison"]; }
    @catch (NSException *e) { printf("rattrape %s\n", e.name.UTF8String); return 0; }
    return 1;
}
