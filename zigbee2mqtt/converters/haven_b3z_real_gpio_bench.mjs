// Explicitly separate capped GPIO bench from the symbolic profile.
// This definition is not an OTA release or a full-stroke actuator.
import {makeRealDefinition} from "./haven_b3z_real_sim.mjs";
export default makeRealDefinition(true);
