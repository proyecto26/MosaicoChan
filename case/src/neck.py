"""Height of the neck. The checks and the 3D page take it from here.

GAP is the space between the top of the feet and the underside of the brackets
on a finished neck, with the horn and its screw in place. Nobody has measured it
yet. 4.67 comes from a horn drawn with typical sizes, in which the shaft of the
servo could still go 0.5 mm deeper, so a real neck may sit lower.

The printed parts do not depend on it. They clear each other with a gap of 2.5 mm
or more.
"""
GAP = 4.67
UNDERSIDE = -3.59         # of the brackets, in their own frame
FEET = 8.2                # top of the feet over the desk
SEAT = FEET + GAP - UNDERSIDE           # the origin of that frame over the desk
