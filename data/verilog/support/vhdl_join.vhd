-- Join for the VHDL units of the Verilog flow (the FloPoCo float wrappers).
-- They used to instantiate the Verilog join_type, a VHDL-to-Verilog instance
-- that xsim (2019.2 to 2022.1) cannot simulate: its kernel aborts at time 0.
library ieee;
use ieee.std_logic_1164.all;

entity vhdl_join is
  generic (
    SIZE : integer
  );
  port (
    -- inputs
    ins_valid  : in std_logic_vector(SIZE - 1 downto 0);
    outs_ready : in std_logic;
    -- outputs
    outs_valid : out std_logic;
    ins_ready  : out std_logic_vector(SIZE - 1 downto 0)
  );
end entity;

architecture arch of vhdl_join is
begin
  process (ins_valid, outs_ready)
    variable allValid    : std_logic;
    variable othersValid : std_logic;
  begin
    allValid := '1';
    for i in 0 to SIZE - 1 loop
      allValid := allValid and ins_valid(i);
    end loop;
    outs_valid <= allValid;

    -- Input i is ready when the output is ready and every other input is valid
    for i in 0 to SIZE - 1 loop
      othersValid := '1';
      for j in 0 to SIZE - 1 loop
        if i /= j then
          othersValid := othersValid and ins_valid(j);
        end if;
      end loop;
      ins_ready(i) <= othersValid and outs_ready;
    end loop;
  end process;
end architecture;
