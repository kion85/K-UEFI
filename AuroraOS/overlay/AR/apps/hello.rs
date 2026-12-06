fn main() {
    println!("Hello from Rust on AuroraOS!");
    println!("Kernel: {}", std::fs::read_to_string("/proc/sys/kernel/osrelease").unwrap().trim());
    for argument in std::env::args().skip(1) {
        println!("argument: {argument}");
    }
}
