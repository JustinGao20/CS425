import random
import string

# Function to generate a random word of a specified length
def generate_random_word(length=5):
    letters = string.ascii_letters
    return ''.join(random.choice(letters) for _ in range(length))

# Function to insert patterns randomly into a list of lines
def insert_pattern(lines, pattern, count):
    for _ in range(count):
        position = random.randint(0, len(lines))
        lines.insert(position, pattern)

# Function to generate a file with random lines and patterns
def generate_file(file_name, special_pattern=None, special_pattern_count=0):
    lines = []

    # Generate 3000 random lines with 3-10 words per line
    for _ in range(3000):
        num_words = random.randint(3, 10)
        random_line = ' '.join(generate_random_word(random.randint(3, 8)) for _ in range(num_words))
        lines.append(random_line)

    # Insert "This is a rare pattern" (2-10 times) at random positions
    insert_pattern(lines, "This is a rare pattern", random.randint(2, 10))

    # Insert "This is an infrequent pattern" (20-100 times) at random positions
    insert_pattern(lines, "This is an infrequent pattern", random.randint(20, 100))

    # Insert "This is a frequent pattern" (200-500 times) at random positions
    insert_pattern(lines, "This is a frequent pattern", random.randint(200, 500))

    # Insert the special pattern if provided
    if special_pattern:
        insert_pattern(lines, special_pattern, special_pattern_count)

    # Write all the lines to the file
    with open(file_name, "w") as file:
        for line in lines:
            file.write(line + "\n")

# Generate 10 files with names test_logi.log (i from 1 to 10)
file_names = [f"test_log{i}.log" for i in range(1, 11)]

# Select a random file for the "This pattern occurs in one file only"
one_file_index = random.choice(range(10))
one_file_pattern = "This pattern occurs in one file only"

# Select 3-5 random files for "This pattern occurs in only some files"
some_files_count = random.randint(3, 5)
some_files_indices = random.sample(range(10), some_files_count)
some_files_pattern = "This pattern occurs in only some files"

# Generate files with special patterns where applicable
for i in range(10):
    file_name = file_names[i]
    
    if i == one_file_index:
        # Add the "This pattern occurs in one file only" to this file
        generate_file(file_name, special_pattern=one_file_pattern, special_pattern_count=random.randint(10, 100))
    
    elif i in some_files_indices:
        # Add the "This pattern occurs in only some files" to these files
        generate_file(file_name, special_pattern=some_files_pattern, special_pattern_count=random.randint(10, 100))
    
    else:
        # Generate regular file with no special pattern
        generate_file(file_name)

print("10 log files have been generated with special patterns in selected files.")
