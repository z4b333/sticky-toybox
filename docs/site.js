// Shared by every page: the phone menu, and the version chip in the header.
(function () {
  var hdr = document.querySelector('.site-header');
  var btn = document.getElementById('menubtn');
  if (hdr && btn) {
    btn.addEventListener('click', function () {
      var open = hdr.classList.toggle('open');
      btn.setAttribute('aria-expanded', open ? 'true' : 'false');
    });
  }
  // The number the Sticky would install from this site, read from the file
  // make_image.sh writes beside the firmware. Hidden until known: an empty
  // chip saying "loading" is worse than no chip.
  var chip = document.getElementById('hdr-ver');
  if (chip) {
    fetch('firmware/version.json', { cache: 'no-cache' })
      .then(function (r) { return r.json(); })
      .then(function (v) {
        if (!v || !v.version) return;
        chip.textContent = v.version;
        chip.title = 'Latest firmware, built ' + v.date;
        chip.hidden = false;
      })
      .catch(function () {});
  }
})();
