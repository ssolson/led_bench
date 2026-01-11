from graphviz import Digraph

dot = Digraph(comment='Desk Electronics Setup', format='png')
dot.attr(rankdir='TB', compound='true')

# --- STAGE 1: CENTRAL POWER ---
with dot.subgraph(name='cluster_stage1') as s1:
    s1.attr(label='Stage 1: Central Power (Floor/Wall)', style='filled', color='lightgrey')
    s1.node('Wall', 'Wall Outlet', shape='box')
    s1.node('PSU', 'Mean Well LRS-150-24', shape='box')
    s1.node('Split', 'Wago / Splitter', shape='diamond')

    s1.edge('Wall', 'PSU', label='AC')
    s1.edge('PSU', 'Split', label='24V DC')

# --- STAGE 3: DESK A CONTROLLER ---
with dot.subgraph(name='cluster_stage3') as s3:
    s3.attr(label='Stage 3: Local Controller (Desk A)', style='dashed')

    s3.node('DeskA_Input', 'XT60 Connector A', shape='invhouse')
    s3.node('Buck', 'Buck Converter\nLM2596 (24V→5V)')
    s3.node('Pico', 'Raspberry Pi Pico Zero\nRP2040', shape='component')
    s3.node(
        'Encoder',
        'EC11 Encoder\n'
        'GND → GND\n'
        'S1  → GP10\n'
        'S2  → GP11\n'
        'Key → GP12\n'
        '5V  → 5V (optional)',
        shape='box'
    )

    s3.node(
        'Shifter',
        'SN74AHCT125N Level Shifter\n'
        'Pin 14 → 5V\n'
        'Pin 7  → GND\n'
        'Pin 1  (/OE1) → GND\n'
        'Pin 2  (1A)  ← GP28\n'
        'Pin 3  (1Y)  → WS2811 DATA\n'
        '(330Ω series)',
        shape='box'
    )

    s3.node(
        'MOSFET',
        'IRLZ44N MOSFET (TO-220)\n'
        '┌─────────────┐\n'
        '│ G   D   S   │\n'
        '│ │   │   │   │\n'
        '└─┼───┼───┼───┘\n'
        '  │   │   └→ GND (common)\n'
        '  │   └→ White Strip GND (−)\n'
        '  └→ GP29 (PWM from Pico)',
        shape='box'
    )

    s3.node('LED_White_PWR', 'White Strip +24V', shape='plaintext')
    s3.node('LED_White_GND', 'White Strip −\n(to MOSFET Drain)', shape='plaintext')
    s3.node('LED_RGB_PWR', 'WS2811 Strip +24V', shape='plaintext')
    s3.node('RGB_Data', 'WS2811 DATA', shape='plaintext')

    # Power routing
    s3.edge('DeskA_Input', 'Buck', label='24V')
    s3.edge('Buck', 'Pico', label='5V')
    s3.edge('Buck', 'Shifter', label='5V')
    s3.edge('DeskA_Input', 'LED_White_PWR', label='24V')
    s3.edge('DeskA_Input', 'LED_RGB_PWR', label='24V')

    # Grounds
    s3.edge('Buck', 'Shifter', label='GND', style='dotted')
    s3.edge('Buck', 'Pico', label='GND', style='dotted')

    # Control paths
    s3.edge('Encoder', 'Pico', label='GP10/11/12')
    s3.edge('Pico', 'Shifter', label='GP28 → Pin 2 (1A)')
    s3.edge('Shifter', 'RGB_Data', label='Pin 3 (1Y) via 330Ω')

    s3.edge('Pico', 'MOSFET', label='GP29 → Gate')
    s3.edge('MOSFET', 'LED_White_GND', label='Drain')
    s3.edge('Buck', 'MOSFET', label='GND → Source', style='dotted')

# --- DESK B ---
with dot.subgraph(name='cluster_deskB') as sb:
    sb.attr(label='Desk B (Identical Copy)', style='dashed')
    sb.node('DeskB_Input', 'XT60 Connector B', shape='invhouse')

# --- MAIN HARNESS ---
dot.edge('Split', 'DeskA_Input', label='18AWG Silicone')
dot.edge('Split', 'DeskB_Input', label='18AWG Silicone')

dot.render('desk_setup_diagram', view=True)
print("Graph generated as desk_setup_diagram.png")
